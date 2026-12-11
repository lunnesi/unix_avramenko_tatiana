#include <linux/blk-mq.h>
#include <linux/blkdev.h>
#include <linux/highmem.h>
#include <linux/module.h>
#include <linux/string.h>

#define DEVICE_NAME "zeroblk"
#define DEVICE_CAPACITY_MB 1024UL
#define SECTOR_SIZE_BYTES 512UL
#define DEVICE_CAPACITY_SECTORS \
    ((DEVICE_CAPACITY_MB * 1024UL * 1024UL) / SECTOR_SIZE_BYTES)
#define ZERO_QUEUE_DEPTH 128

static struct blk_mq_tag_set zero_tag_set;
static struct gendisk *zero_disk;
static blk_status_t zero_queue_rq(struct blk_mq_hw_ctx *hctx,
                                  const struct blk_mq_queue_data *bd)
{
    struct request *rq = bd->rq;
    struct req_iterator iter;
    struct bio_vec bvec;
    blk_status_t status = BLK_STS_OK;

    (void)hctx;

    blk_mq_start_request(rq);

    if (req_op(rq) != REQ_OP_READ) {
        status = BLK_STS_NOTSUPP;
        goto out;
    }

    rq_for_each_segment(bvec, rq, iter) {
        void *page_addr;

        page_addr = kmap_local_page(bvec.bv_page);
        memset((char *)page_addr + bvec.bv_offset, 0, bvec.bv_len);
        kunmap_local(page_addr);
    }

out:
    blk_mq_end_request(rq, status);
    return BLK_STS_OK;
}

static const struct blk_mq_ops zero_mq_ops = {
    .queue_rq = zero_queue_rq,
};

static const struct block_device_operations zero_fops = {
    .owner = THIS_MODULE,
};

static int __init zeroblk_init(void)
{
    int ret;

    memset(&zero_tag_set, 0, sizeof(zero_tag_set));
    zero_tag_set.ops = &zero_mq_ops;
    zero_tag_set.nr_hw_queues = 1;
    zero_tag_set.queue_depth = ZERO_QUEUE_DEPTH;
    zero_tag_set.numa_node = NUMA_NO_NODE;

    ret = blk_mq_alloc_tag_set(&zero_tag_set);
    if (ret) {
        pr_err(DEVICE_NAME ": failed to allocate blk-mq tag set: %d\n", ret);
        return ret;
    }

    zero_disk = blk_mq_alloc_disk(&zero_tag_set, NULL, NULL);
    if (IS_ERR(zero_disk)) {
        ret = PTR_ERR(zero_disk);
        zero_disk = NULL;
        pr_err(DEVICE_NAME ": failed to allocate disk: %d\n", ret);
        goto out_free_tag_set;
    }

    strscpy(zero_disk->disk_name, DEVICE_NAME, DISK_NAME_LEN);
    zero_disk->fops = &zero_fops;
    zero_disk->flags |= GENHD_FL_NO_PART;

    set_capacity(zero_disk, DEVICE_CAPACITY_SECTORS);

    ret = add_disk(zero_disk);
    if (ret) {
        pr_err(DEVICE_NAME ": failed to register disk: %d\n", ret);
        goto out_put_disk;
    }

    set_disk_ro(zero_disk, true);

    pr_info(DEVICE_NAME ": registered /dev/%s, capacity %lu MiB, read-only\n",
            DEVICE_NAME, DEVICE_CAPACITY_MB);
    return 0;

out_put_disk:
    put_disk(zero_disk);
    zero_disk = NULL;
out_free_tag_set:
    blk_mq_free_tag_set(&zero_tag_set);
    return ret;
}

static void __exit zeroblk_exit(void)
{
    if (zero_disk) {
        del_gendisk(zero_disk);
        put_disk(zero_disk);
        zero_disk = NULL;
    }

    blk_mq_free_tag_set(&zero_tag_set);
    pr_info(DEVICE_NAME ": module unloaded\n");
}

module_init(zeroblk_init);
module_exit(zeroblk_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Student");
MODULE_DESCRIPTION("Read-only zero-filled virtual block device");
MODULE_VERSION("1.0");
