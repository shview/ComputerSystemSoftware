// LAB6 CHALLENGE1 SJF 2510718 李东
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

void sjf_set_estimated_ticks(struct proc_struct *proc, uint32_t ticks)
{
    assert(proc != NULL);
    proc->sjf_estimated_ticks = ticks;
}

static void SJF_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void SJF_enqueue(struct run_queue *rq, struct proc_struct *proc)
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

static void SJF_dequeue(struct run_queue *rq, struct proc_struct *proc)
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

static struct proc_struct *SJF_pick_next(struct run_queue *rq)
{
    list_entry_t *head = &rq->run_list;
    if (list_empty(head))
    {
        return NULL;
    }

    // 从队首开始，仅用已知且更短的估时替换候选，平局时保留先入队者。
    list_entry_t *le = list_next(head);
    struct proc_struct *best = le2proc(le, run_link);
    while ((le = list_next(le)) != head)
    {
        struct proc_struct *proc = le2proc(le, run_link);
        uint32_t ticks = proc->sjf_estimated_ticks;
        if (ticks != 0 && (best->sjf_estimated_ticks == 0 || ticks < best->sjf_estimated_ticks))
        {
            best = proc;
        }
    }
    return best;
}

static void SJF_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // 非抢占式 SJF 只在调度时比较估时，保留已有的主动调度请求。
    (void)rq;
    (void)proc;
}

struct sched_class sjf_sched_class = {
    .name = "SJF_scheduler",
    .init = SJF_init,
    .enqueue = SJF_enqueue,
    .dequeue = SJF_dequeue,
    .pick_next = SJF_pick_next,
    .proc_tick = SJF_proc_tick,
};
