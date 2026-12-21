// LAB6 CHALLENGE1 FIFO 2510718 李东
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

static void FIFO_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void FIFO_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc == idleproc || proc->rq != NULL)
    {
        return;
    }
    assert(list_empty(&proc->run_link));

    list_add_before(&rq->run_list, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

static void FIFO_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != rq)
    {
        return;
    }
    assert(rq->proc_num > 0 && !list_empty(&proc->run_link));

    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *FIFO_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list))
    {
        return NULL;
    }
    return le2proc(list_next(&rq->run_list), run_link);
}

static void FIFO_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // FIFO 不按时间片抢占，也不清除进程主动让出 CPU 时设置的 need_resched。
    (void)rq;
    (void)proc;
}

struct sched_class fifo_sched_class = {
    .name = "FIFO_scheduler",
    .init = FIFO_init,
    .enqueue = FIFO_enqueue,
    .dequeue = FIFO_dequeue,
    .pick_next = FIFO_pick_next,
    .proc_tick = FIFO_proc_tick,
};
