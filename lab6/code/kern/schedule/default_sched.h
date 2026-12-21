#ifndef __KERN_SCHEDULE_SCHED_RR_H__
#define __KERN_SCHEDULE_SCHED_RR_H__

#include <sched.h>

extern struct sched_class default_sched_class;
extern struct sched_class stride_sched_class;

// LAB6 CHALLENGE1 FIFO 2510718 李东
extern struct sched_class fifo_sched_class;

// LAB6 CHALLENGE1 SJF 2510718 李东
extern struct sched_class sjf_sched_class;
// 进程登记后可设置或更新预计运行时间，传入 0 清除估计。
void sjf_set_estimated_ticks(struct proc_struct *proc, uint32_t ticks);

#endif /* !__KERN_SCHEDULE_SCHED_RR_H__ */

