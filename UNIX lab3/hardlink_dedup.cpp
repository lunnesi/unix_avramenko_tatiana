#include <clocale>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include <openssl/evp.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace std;
using namespace filesystem;

struct FileInfo {
    path filePath;
    dev_t device;
    ino_t inode;
};

string calculateHash(const path& filePath) {
    ifstream file(filePath, ios::binary);
    if (!file) {
        throw runtime_error("cannot open file");
    }

    unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(
        EVP_MD_CTX_new(), EVP_MD_CTX_free
    );

    if (!context) {
        throw runtime_error("cannot create hash context");
    }

    if (EVP_DigestInit_ex(context.get(), EVP_sha256(), nullptr) != 1) {
        throw runtime_error("cannot initialize SHA-256");
    }

    char buffer[64 * 1024];
    while (file) {
        file.read(buffer, sizeof(buffer));
        streamsize bytesRead = file.gcount();

        if (bytesRead > 0) {
            if (EVP_DigestUpdate(context.get(), buffer,
                                 static_cast<size_t>(bytesRead)) != 1) {
                throw runtime_error("cannot update hash");
            }
        }
    }

    if (file.bad()) {
        throw runtime_error("error while reading file");
    }

    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digestLength = 0;

    if (EVP_DigestFinal_ex(context.get(), digest, &digestLength) != 1) {
        throw runtime_error("cannot finish hash calculation");
    }

    ostringstream result;
    result << hex;
    for (unsigned int i = 0; i < digestLength; ++i) {
        result.width(2);
        result.fill('0');
        result << static_cast<unsigned int>(digest[i]);
    }

    return result.str();
}

bool replaceWithHardLink(const path& keptFile,
                         const path& duplicateFile,
                         unsigned long long& tempCounter) {
    path parent = duplicateFile.parent_path();
    if (parent.empty()) {
        parent = ".";
    }

    path tempFile;
    bool linked = false;

    for (int attempt = 0; attempt < 100; ++attempt) {
        string tempName = ".hardlink_tmp_" + to_string(getpid()) + "_" +
                          to_string(tempCounter++);
        tempFile = parent / tempName;

        if (link(keptFile.c_str(), tempFile.c_str()) == 0) {
            linked = true;
            break;
        }

        if (errno != EEXIST) {
            cerr << "Cannot create temporary hard link for "
                 << duplicateFile << ": " << strerror(errno) << '\n';
            return false;
        }
    }

    if (!linked) {
        cerr << "Cannot choose a free temporary name for "
             << duplicateFile << '\n';
        return false;
    }

    if (rename(tempFile.c_str(), duplicateFile.c_str()) != 0) {
        int savedError = errno;
        unlink(tempFile.c_str());
        cerr << "Cannot replace " << duplicateFile << ": "
             << strerror(savedError) << '\n';
        return false;
    }

    return true;
}

int main(int argc, char* argv[]) {
    setlocale(LC_ALL, "RU");

    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <directory>\n";
        return 1;
    }

    try {
        path root = argv[1];

        if (!exists(root) || !is_directory(root)) {
            cerr << "Error: the specified path is not a directory.\n";
            return 1;
        }

        unordered_map<string, vector<FileInfo>> filesByHash;

        unsigned long long filesChecked = 0;
        unsigned long long linksCreated = 0;
        unsigned long long tempCounter = 0;

        error_code ec;
        recursive_directory_iterator it(
            root, directory_options::skip_permission_denied, ec
        );
        recursive_directory_iterator end;

        if (ec) {
            cerr << "Cannot open directory: " << ec.message() << '\n';
            return 1;
        }

        while (it != end) {
            path currentPath = it->path();
            it.increment(ec);

            if (ec) {
                cerr << "Directory traversal warning: " << ec.message() << '\n';
                ec.clear();
            }

            error_code statusError;
            file_status status = symlink_status(currentPath, statusError);
            if (statusError) {
                cerr << "Cannot inspect " << currentPath << ": "
                     << statusError.message() << '\n';
                continue;
            }

            if (!is_regular_file(status)) {
                continue;
            }

            struct stat info {};
            if (stat(currentPath.c_str(), &info) != 0) {
                cerr << "Cannot get file information for " << currentPath
                     << ": " << strerror(errno) << '\n';
                continue;
            }

            if (!S_ISREG(info.st_mode)) {
                continue;
            }

            ++filesChecked;

            string hash;
            try {
                hash = calculateHash(currentPath);
            } catch (const exception& error) {
                cerr << "Cannot hash " << currentPath << ": "
                     << error.what() << '\n';
                continue;
            }

            vector<FileInfo>& sameHashFiles = filesByHash[hash];
            auto representative = sameHashFiles.begin();

            while (representative != sameHashFiles.end() &&
                   representative->device != info.st_dev) {
                ++representative;
            }

            if (representative == sameHashFiles.end()) {
                sameHashFiles.push_back({currentPath, info.st_dev, info.st_ino});
                continue;
            }

            if (representative->inode == info.st_ino) {
                continue;
            }

            if (replaceWithHardLink(representative->filePath,
                                    currentPath, tempCounter)) {
                ++linksCreated;
                cout << "Hard link created: " << currentPath
                     << " -> " << representative->filePath << '\n';
            }
        }

        cout << "\nFiles checked: " << filesChecked << '\n';
        cout << "Hard links created: " << linksCreated << '\n';
        return 0;
    } catch (const filesystem_error& error) {
        cerr << "Filesystem error: " << error.what() << '\n';
        return 1;
    } catch (const exception& error) {
        cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
