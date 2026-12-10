
#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/workqueue.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/random.h>

#define WORK_COUNT 5
#define MAX_ACTIVE 2
#define MIN_STAGES 2
#define MAX_STAGES 5

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Student");
MODULE_DESCRIPTION("Long works using workqueue");

struct lab_work {
    struct work_struct work;
    unsigned int id;
    unsigned int stages;
    unsigned int completed;
};

static struct workqueue_struct *lab_queue;
static struct lab_work *works[WORK_COUNT];


static void lab_work_handler(struct work_struct *work)
{
    struct lab_work *item;
    unsigned int stage;


    item = container_of(work, struct lab_work, work);

    pr_info("work %u: started, stages=%u\n",
            item->id, item->stages);

    for (stage = 0; stage < item->stages; ++stage) {

        pr_info("work %u: stage %u/%u\n",
                item->id, stage + 1, item->stages);

        msleep(1000);

        item->completed = stage + 1;
    }

    pr_info("work %u: finished (%u/%u)\n",
            item->id, item->completed, item->stages);
}


static void free_works(void)
{
    unsigned int i;

    for (i = 0; i < WORK_COUNT; ++i) {
        kfree(works[i]);
        works[i] = NULL;
    }
}


static int __init lab_init(void)
{
    unsigned int i;

    pr_info("workqueue_lab: module loading\n");

    lab_queue = alloc_workqueue(
        "tsulab_queue",
        WQ_UNBOUND,
        MAX_ACTIVE
    );

    if (!lab_queue) {
        pr_err("workqueue_lab: cannot create queue\n");
        return -ENOMEM;
    }

    pr_info("workqueue_lab: queue created, max_active=%d\n",
            MAX_ACTIVE);

    for (i = 0; i < WORK_COUNT; ++i) {

        works[i] = kzalloc(sizeof(*works[i]), GFP_KERNEL);

        if (!works[i]) {
            pr_err("workqueue_lab: memory allocation failed\n");
            goto error;
        }

        works[i]->id = i + 1;

        works[i]->stages =
            MIN_STAGES +
            get_random_u32() % (MAX_STAGES - MIN_STAGES + 1);

        works[i]->completed = 0;


        INIT_WORK(&works[i]->work, lab_work_handler);

        if (!queue_work(lab_queue, &works[i]->work)) {
            pr_err("workqueue_lab: cannot queue work %u\n", i + 1);
            goto error;
        }

        pr_info("workqueue_lab: work %u queued, stages=%u\n",
                works[i]->id, works[i]->stages);
    }

    pr_info("workqueue_lab: all works queued\n");

    return 0;

error:

    flush_workqueue(lab_queue);

    destroy_workqueue(lab_queue);
    lab_queue = NULL;

    free_works();

    return -ENOMEM;
}


static void __exit lab_exit(void)
{
    unsigned int i;

    pr_info("workqueue_lab: module unloading\n");


    flush_workqueue(lab_queue);

    destroy_workqueue(lab_queue);
    lab_queue = NULL;

    for (i = 0; i < WORK_COUNT; ++i) {

        if (!works[i])
            continue;

        if (works[i]->completed == works[i]->stages) {
            pr_info("work %u: completed successfully\n",
                    works[i]->id);
        } else {
            pr_info("work %u: cancelled (%u/%u)\n",
                    works[i]->id,
                    works[i]->completed,
                    works[i]->stages);
        }
    }

    free_works();

    pr_info("workqueue_lab: all works finished, resources released\n");
}

module_init(lab_init);
module_exit(lab_exit);
