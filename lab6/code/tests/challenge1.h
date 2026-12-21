#include <assert.h>
#include <proc.h>
#include <string.h>

#define JOBS 3

struct challenge_job {
    int arrival;
    int burst;
    int estimate;
};

static void challenge_case(struct sched_class *policy, const char *name,
                           const struct challenge_job jobs[JOBS])
{
    struct run_queue queue = {.max_time_slice = MAX_TIME_SLICE};
    struct proc_struct procs[JOBS];
    memset(procs, 0, sizeof(procs));
    int remaining[JOBS], first[JOBS], end[JOBS], done[JOBS];
    int dispatches = 0, finished = 0, tick = 0;
    struct proc_struct *running = NULL;
    policy->init(&queue);
    assert(policy->pick_next(&queue) == NULL);
    for (int i = 0; i < JOBS; i++) {
        list_init(&procs[i].run_link);
        skew_heap_init(&procs[i].lab6_run_pool);
        procs[i].lab6_priority = 1;
        sjf_set_estimated_ticks(&procs[i], jobs[i].estimate);
        remaining[i] = jobs[i].burst;
        first[i] = -1;
    }

    while (finished < JOBS) {
        assert(tick < 256);
        for (int i = 0; i < JOBS; i++) {
            if (jobs[i].arrival == tick) {
                policy->enqueue(&queue, &procs[i]);
                unsigned int count = queue.proc_num;
                policy->enqueue(&queue, &procs[i]);
                assert(queue.proc_num == count);
            }
        }
        if (running == NULL || running->need_resched) {
            if (running != NULL) {
                running->need_resched = 0;
                policy->enqueue(&queue, running);
            }
            running = policy->pick_next(&queue);
            if (running != NULL) {
                policy->dequeue(&queue, running);
                assert(running->rq == NULL);
                dispatches++;
            }
        }
        if (running != NULL) {
            int i = running - procs;
            if (first[i] < 0) {
                first[i] = tick;
            }
            policy->proc_tick(&queue, running);
            if (policy == &fifo_sched_class || policy == &sjf_sched_class) {
                assert(!running->need_resched);
            }
            if (--remaining[i] == 0) {
                end[i] = tick + 1;
                done[finished++] = i;
                running = NULL;
            }
        }
        tick++;
    }
    assert(queue.proc_num == 0 && policy->pick_next(&queue) == NULL);
    if (strcmp(name, "mixed") == 0) {
        if (policy == &fifo_sched_class) {
            assert(first[0] == 0 && first[1] == 12 && first[2] == 15);
        } else if (policy == &sjf_sched_class) {
            assert(first[1] == 0 && first[2] == 3 && first[0] == 9);
        } else if (policy == &default_sched_class) {
            assert(first[0] == 0 && first[1] == 5 && first[2] == 8);
        }
    } else if (strcmp(name, "late") == 0) {
        if (policy == &fifo_sched_class || policy == &sjf_sched_class) {
            assert(first[0] == 0 && done[0] == 0 && first[1] == 12);
        } else if (policy == &default_sched_class) {
            assert(first[1] == 5 && done[0] == 1);
        }
    } else if (policy == &sjf_sched_class) {
        assert(done[0] == 1 && done[1] == 2 && done[2] == 0);
    }

    int response = 0, waiting = 0, turnaround = 0;
    for (int i = 0; i < JOBS; i++) {
        assert(first[i] >= jobs[i].arrival);
        assert(end[i] - first[i] >= jobs[i].burst);
        response += first[i] - jobs[i].arrival;
        turnaround += end[i] - jobs[i].arrival;
        waiting += end[i] - jobs[i].arrival - jobs[i].burst;
    }
    cprintf("%s %s done=%c%c%c response_sum=%d wait_sum=%d turn_sum=%d dispatch=%d\n",
            name, policy->name, 'A' + done[0], 'A' + done[1], 'A' + done[2],
            response, waiting, turnaround, dispatches);
}

static void challenge1_check(void)
{
    static const struct challenge_job mixed[JOBS] = {{0,12,12},{0,3,3},{0,6,6}};
    static const struct challenge_job late[JOBS] = {{0,12,12},{2,2,2},{4,4,4}};
    static const struct challenge_job tie[JOBS] = {{0,5,0},{0,3,3},{0,3,3}};
    struct sched_class *policies[] = {&default_sched_class, &stride_sched_class,
                                      &fifo_sched_class, &sjf_sched_class};
    for (unsigned int i = 0; i < sizeof(policies) / sizeof(policies[0]); i++) {
        challenge_case(policies[i], "mixed", mixed);
        challenge_case(policies[i], "late", late);
        challenge_case(policies[i], "tie", tie);
    }
    cprintf("[Challenge 1] scheduler case matrix PASS\n");
}
