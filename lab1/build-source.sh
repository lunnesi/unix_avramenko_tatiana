#!/bin/sh

# Коды возврата:
# 0 — успех; 2 — неверные аргументы; 3 — исходник/Output некорректен;
# 4 — неподдерживаемый тип; 5 — отсутствует компилятор; 6 — ошибка сборки;
# 7 — ошибка работы с временным/выходным файлом.

tmpdir=

cleanup() {
    cleanup_status=$?
    trap - 0
    trap '' HUP INT QUIT PIPE TERM

    if [ -n "$tmpdir" ] && [ -d "$tmpdir" ]; then
        if ! rm -rf "$tmpdir"; then
            printf 'Ошибка: не удалось удалить временный каталог: %s\n' "$tmpdir" >&2
            if [ "$cleanup_status" -eq 0 ]; then
                cleanup_status=7
            fi
        fi
    fi

    exit "$cleanup_status"
}

trap 'cleanup' 0
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 131' QUIT
trap 'exit 141' PIPE
trap 'exit 143' TERM

if [ "$#" -ne 1 ]; then
    printf 'Использование: %s исходный_файл\n' "$0" >&2
    exit 2
fi

src=$1
case "$src" in
    /*) ;;
    *) src=$PWD/$src ;;
esac

if [ ! -f "$src" ] || [ ! -r "$src" ]; then
    printf 'Ошибка: исходный файл не существует или недоступен для чтения: %s\n' "$src" >&2
    exit 3
fi

src_dir=${src%/*}
src_base=${src##*/}
if [ -z "$src_dir" ]; then
    src_dir=/
fi

case "$src_base" in
    *.c)   kind=c ;;
    *.cc|*.cpp|*.cxx|*.C) kind=cxx ;;
    *.tex) kind=tex ;;
    *)
        printf 'Ошибка: неподдерживаемое расширение файла: %s\n' "$src_base" >&2
        exit 4
        ;;
esac

# Ищем строку Output: только в однострочных комментариях C/C++ или TeX,
# а также в строках продолжения многострочного комментария C/C++.
output_name=$(
    awk '
    function trim(s) {
        sub(/^[ \t]*/, "", s)
        sub(/[ \t\r]*$/, "", s)
        return s
    }
    {
        line = $0
        if (line ~ /^[ \t]*\/\//) {
            sub(/^[ \t]*\/\//, "", line)
        } else if (line ~ /^[ \t]*\/\*/) {
            sub(/^[ \t]*\/\*/, "", line)
        } else if (line ~ /^[ \t]*\*/) {
            sub(/^[ \t]*\*/, "", line)
        } else if (line ~ /^[ \t]*%/) {
            sub(/^[ \t]*%/, "", line)
        } else {
            next
        }

        line = trim(line)
        if (line ~ /^Output:[ \t]*/) {
            sub(/^Output:[ \t]*/, "", line)
            sub(/[ \t]*\*\/[ \t]*$/, "", line)
            line = trim(line)
            if (line != "") {
                count++
                if (count == 1) value = line
            }
        }
    }
    END {
        if (count == 1) print value
        else if (count > 1) exit 2
        else exit 1
    }' "$src"
)
parse_status=$?
case "$parse_status" in
    0) ;;
    1)
        printf 'Ошибка: в исходном файле не найден комментарий Output: ИМЯ_ФАЙЛА\n' >&2
        exit 3
        ;;
    2)
        printf 'Ошибка: найдено несколько непустых комментариев Output:\n' >&2
        exit 3
        ;;
    *)
        printf 'Ошибка: не удалось прочитать комментарий Output:.\n' >&2
        exit 3
        ;;
esac

case "$output_name" in
    ''|.|..|*/*)
        printf 'Ошибка: Output должен содержать только имя файла, без каталогов: %s\n' "$output_name" >&2
        exit 3
        ;;
esac
case "$output_name" in
    *'
'*)
        printf 'Ошибка: имя выходного файла не должно содержать перевод строки.\n' >&2
        exit 3
        ;;
esac

case "$src_dir" in
    /)
        dest=/$output_name
        tmp_template=/.build.XXXXXX
        ;;
    *)
        dest=$start_dir/$output_name
        tmp_template=$src_dir/.build.XXXXXX
        ;;
esac
if [ "$dest" = "$src" ]; then
    printf 'Ошибка: выходной файл не должен совпадать с исходным.\n' >&2
    exit 3
fi
if [ -d "$dest" ]; then
    printf 'Ошибка: путь выходного файла уже является каталогом: %s\n' "$dest" >&2
    exit 7
fi

# Временный каталог создаётся рядом с исходником: итоговый mv остаётся
# в пределах одной файловой системы и обычно выполняется атомарно.
tmpdir=$(mktemp -d "$tmp_template") || {
    printf 'Ошибка: не удалось создать временный каталог рядом с исходником.\n' >&2
    exit 7
}
if [ ! -d "$tmpdir" ]; then
    printf 'Ошибка: mktemp не создал временный каталог.\n' >&2
    exit 7
fi

case "$kind" in
    c)
        compiler=gcc
        if ! command -v "$compiler" >/dev/null 2>&1; then
            printf 'Ошибка: компилятор %s не найден.\n' "$compiler" >&2
            exit 5
        fi

        (
            cd "$tmpdir" || exit 1
            TMPDIR="$tmpdir" "$compiler" -Wall -Wextra -pedantic -O2 \
                -I "$src_dir" -o "$tmpdir/$output_name" "$src"
        )
        build_status=$?
        built_file=$tmpdir/$output_name
        ;;
    cxx)
        compiler=g++
        if ! command -v "$compiler" >/dev/null 2>&1; then
            printf 'Ошибка: компилятор %s не найден.\n' "$compiler" >&2
            exit 5
        fi

        (
            cd "$tmpdir" || exit 1
            TMPDIR="$tmpdir" "$compiler" -Wall -Wextra -pedantic -O2 \
                -I "$src_dir" -o "$tmpdir/$output_name" "$src"
        )
        build_status=$?
        built_file=$tmpdir/$output_name
        ;;
    tex)
        case "$output_name" in
            *.pdf) jobname=${output_name%.pdf} ;;
            *)
                printf 'Ошибка: для TeX выходное имя должно оканчиваться на .pdf: %s\n' "$output_name" >&2
                exit 3
                ;;
        esac
        if [ -z "$jobname" ]; then
            printf 'Ошибка: имя PDF-файла не может быть пустым.\n' >&2
            exit 3
        fi

        tex_engine=${TEX_ENGINE:-pdflatex}
        if ! command -v "$tex_engine" >/dev/null 2>&1; then
            printf 'Ошибка: TeX-компилятор %s не найден. Установите его или задайте TEX_ENGINE.\n' "$tex_engine" >&2
            exit 5
        fi

        (
            cd "$src_dir" || exit 1
            TMPDIR="$tmpdir" "$tex_engine" -interaction=nonstopmode \
                -halt-on-error -file-line-error -jobname="$jobname" \
                -output-directory="$tmpdir" "$src_base" || exit $?
            # Второй проход нужен для разрешения перекрёстных ссылок и оглавления.
            TMPDIR="$tmpdir" "$tex_engine" -interaction=nonstopmode \
                -halt-on-error -file-line-error -jobname="$jobname" \
                -output-directory="$tmpdir" "$src_base"
        )
        build_status=$?
        built_file=$tmpdir/$jobname.pdf
        ;;
esac

if [ "$build_status" -ne 0 ]; then
    printf 'Ошибка: сборка завершилась с кодом %s.\n' "$build_status" >&2
    exit 6
fi

if [ ! -f "$built_file" ]; then
    printf 'Ошибка: компилятор завершился успешно, но ожидаемый файл не создан: %s\n' "$built_file" >&2
    exit 6
fi

if ! mv "$built_file" "$dest"; then
    printf 'Ошибка: не удалось переместить результат в %s\n' "$dest" >&2
    exit 7
fi

printf 'Сборка успешно завершена: %s\n' "$dest"
exit 0
