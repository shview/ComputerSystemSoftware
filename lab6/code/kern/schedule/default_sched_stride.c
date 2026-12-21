#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

//lab6 function3 2511170
// 单次增加量小于 32 位无符号数取值范围的一半。
#define BIG_STRIDE 0x7FFFFFFFU

static int proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *pa = le2proc(a, lab6_run_pool);
    struct proc_struct *pb = le2proc(b, lab6_run_pool);
    // 用无符号减法保留回绕后的差值，再检查最高位。
    uint32_t diff = pa->lab6_stride - pb->lab6_stride;
    if (diff == 0) {
        return 0;
    }
    return (diff & 0x80000000U) ? -1 : 1;
}

static void stride_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    if (rq->max_time_slice <= 0) {
        rq->max_time_slice = MAX_TIME_SLICE;
    }
}

static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc == idleproc || proc->rq != NULL) {
        return;
    }
    // 保留未用完的时间片和之前的累计值。
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice) {
        proc->time_slice = rq->max_time_slice;
    }
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                        &proc->lab6_run_pool, proc_stride_comp_f);
    proc->rq = rq;
    rq->proc_num++;
}

static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != rq) {
        return;
    }
    assert(rq->proc_num > 0 && rq->lab6_run_pool != NULL);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                        &proc->lab6_run_pool, proc_stride_comp_f);
    skew_heap_init(&proc->lab6_run_pool);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL) {
        return NULL;
    }
    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    uint32_t priority = proc->lab6_priority ? proc->lab6_priority : 1;
    uint32_t step = BIG_STRIDE / priority;
    // 防止优先级很大时整数除法得到 0。框架随后将选中的堆顶出队。
    proc->lab6_stride += step ? step : 1;
    return proc;
}

static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc != idleproc && proc->time_slice > 0) {
        proc->time_slice--;
    }
    if (proc == idleproc || proc->time_slice <= 0) {
        proc->need_resched = 1;
    }
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
