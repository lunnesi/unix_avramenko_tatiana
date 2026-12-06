
#include <linux/errno.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/timekeeping.h>
#include <linux/uaccess.h>

#define PROC_NAME "tsulab"

static struct proc_dir_entry *proc_file;

static ssize_t tsulab_read(struct file *file, char __user *buffer,
                           size_t buffer_length, loff_t *offset)
{
    char message[64];
    int message_length;
    size_t bytes_to_copy;
    u64 uptime_seconds;

    uptime_seconds = ktime_get_boottime_seconds();

    message_length = scnprintf(message, sizeof(message),
                               "System uptime: %llu seconds\n",
                               (unsigned long long)uptime_seconds);

    if (*offset < 0)
        return -EINVAL;
    if (*offset >= message_length)
        return 0;

    bytes_to_copy = message_length - *offset;
    if (bytes_to_copy > buffer_length)
        bytes_to_copy = buffer_length;

    if (copy_to_user(buffer, message + *offset, bytes_to_copy))
        return -EFAULT;

    *offset += bytes_to_copy;
    return bytes_to_copy;
}

static const struct proc_ops proc_file_ops = {
    .proc_read = tsulab_read,
};

static int __init tsulab_init(void)
{
    proc_file = proc_create(PROC_NAME, 0444, NULL, &proc_file_ops);

    if (proc_file == NULL) {
        pr_err("tsulab: cannot create /proc/%s\n", PROC_NAME);
        return -ENOMEM;
    }

    pr_info("Welcome to the Tomsk State University\n");
    return 0;
}

static void __exit tsulab_exit(void)
{
    proc_remove(proc_file);
    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Tomsk State University Linux kernel module");
