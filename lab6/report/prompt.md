# ***李东***

## 第一轮：实现 RR 时间片轮转调度算法

[prompt]

```text
现在开始 Lab6 实验，我负责模块二，即时间片轮转调度算法。

请先仔细阅读工作区内 Lab6 实验手册的模块二要求及 RR 调度算法实现部分，结合已有的 sched.h、sched.c 和 proc.h 理解调度框架及相关数据结构，然后补齐以下文件中的 function2：

D:\PERSONAL_FILE\课程学习\大二上\操作系统实验\lab6\code\kern\schedule\default_sched.c

实现 RR_init()、RR_enqueue()、RR_dequeue()、RR_pick_next() 和 RR_proc_tick() 五个函数，并定义 default_sched_class，将 RR 调度算法接入现有调度框架。

我的核心思路是使用双向链表维护运行队列，可运行进程从队尾入队，每次选择队首进程运行。时钟中断到来时消耗当前进程的时间片，时间片耗尽后设置 need_resched 标志，由调度框架完成重新调度。注意运行队列的初始化、进程数量和所属队列的一致性，以及空队列、重复入队和时间片无效等边界情况。

本轮只完成模块二，保留已有的数据结构和接口，不修改其他模块、测试及实验报告。写完后，将对应 function2 注释中的“YOUR CODE”替换为“2510718 李东”，保留注释的其余部分。

完成后做可独立进行的编译检查，结合现有评分测试检查实现是否符合要求。如果完整运行受其他模块未完成影响，说明原因即可。最后简要说明实现思路和实际验证结果。
```

[response]

```text
已完成 Lab6 模块二，修改文件为 [default_sched.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab6/code/kern/schedule/default_sched.c#L7)。

### 实现内容

- `RR_init`：初始化双向循环链表、进程数量和最大时间片。
- `RR_enqueue`：队尾入队，防止重复入队，修正无效时间片。
- `RR_dequeue`：移除进程，同步更新链表、所属队列和进程数量。
- `RR_pick_next`：选择队首进程，空队列返回 `NULL`。
- `RR_proc_tick`：消耗时间片，耗尽时设置 `need_resched`。

已定义 `default_sched_class`，并按要求保留署名注释 `//lab6 function2 2510718 李东`。

### 验证结果

| 检查项目 | 结果 |
|---|---|
| RISC-V 独立编译（`-Werror`） | ✅ 通过 |
| 原有 RR 评分函数独立运行 | ✅ `[Test RR Scheduler] PASS` |
| 三进程 30 次轮转及边界测试 | ✅ 通过 |
| 完整 `make grade` | ⚠️ 受其他模块影响 |

完整评分在编译阶段因前序实验缺少 `free_list`、`nr_free`、`sys_exit` 等定义而中断，尚未完成整机运行验证。

**已通过文件哈希比对确认，本轮仅修改了 `default_sched.c`，其他模块、测试及实验报告均未改动。**
```

## 第二轮：实现 FIFO 调度算法

[prompt]

```text
接下来完成 Lab6 的 Challenge 1，本轮先实现 FIFO调度算法。

请先阅读 Lab6 实验手册中 Challenge 1 的要求，结合已有的调度器框架和之前实现的 RR 调度算法，在下面的工程中完成实现。

D:\PERSONAL_FILE\课程学习\大二上\操作系统实验\lab6\code

在 kern/schedule/ 下新建 default_sched_fifo.c，实现 FIFO 调度器的五个调度接口，并定义 fifo_sched_class，在对应头文件中补充声明。

我的核心思路是按照进程进入就绪队列的先后顺序进行调度，先到达的进程优先执行。采用非抢占式调度，当前进程持续运行，直到主动让出 CPU、阻塞或者退出，再选择下一个进程。注意运行队列的维护及各种边界情况。

本轮只实现 FIFO 调度算法，新增代码使用“LAB6 CHALLENGE1 FIFO 2510718 李东”注释标明。
```

[response]

```text
已完成 Lab6 Challenge 1 的 **FIFO 非抢占式调度算法**。

### 文件改动

- [default_sched_fifo.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab6/code/kern/schedule/default_sched_fifo.c)：新增五个调度接口及 `fifo_sched_class`。
- [default_sched.h](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab6/code/kern/schedule/default_sched.h)：补充调度类声明。

两处均已添加 `// LAB6 CHALLENGE1 FIFO 2510718 李东` 注释。

### 实现思路

使用双向循环链表维护就绪队列，队尾入队、队首选取。时钟中断不消耗时间片，也不触发抢占。进程主动让出 CPU、阻塞或退出后，由调度框架选择下一个进程。

### 验证结果

| 检查项目 | 结果 |
|---|---|
| RISC-V 独立编译 | ✅ 通过 |
| FIFO 调度顺序 | ✅ 通过 |
| 连续 10000 次时钟节拍不抢占 | ✅ 通过 |
| 空队列、重复入队、跨队列操作 | ✅ 通过 |
| 原有 RR 评分用例 | ✅ 通过 |

以上运行验证在 QEMU 用户模式下独立完成，尚未进行完整内核验证。

**默认调度器仍保留 RR**，仅新增 FIFO 实现和对应声明，其他文件均未修改。
```

## 第三轮：实现 SJF 调度算法

[prompt]

```text
继续完成 Lab6 的 Challenge 1，本轮实现 SJF调度算法。

请先阅读 Lab6 实验手册中 Challenge 1 的要求，结合已有的调度器框架以及之前实现的 RR 和 FIFO 调度算法，在下面的工程中完成实现。

D:\PERSONAL_FILE\课程学习\大二上\操作系统实验\lab6\code

在 kern/schedule/ 下新建 default_sched_sjf.c，实现 SJF 调度器的五个调度接口，并定义 sjf_sched_class，在对应头文件中补充声明。

我的核心思路是每次调度时，从就绪队列中选择预计运行时间最短的进程执行，若预计运行时间相同，则按照先来先服务的原则进行选择。采用非抢占式调度，正在运行的进程不会因为更短作业的到来而被抢占。

考虑到现有进程控制块中没有直接记录作业预计运行时间的字段，请设计合理的方式记录和设置该信息，并妥善处理未指定预计运行时间的情况。

本轮只实现 SJF 调度算法，新增代码使用“LAB6 CHALLENGE1 SJF 2510718 李东”注释标明。
```

[response]

```text
已完成 Lab6 Challenge 1 的 **SJF 非抢占式短作业优先调度算法**。

### 文件改动

| 文件 | 修改内容 |
|---|---|
| [default_sched_sjf.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab6/code/kern/schedule/default_sched_sjf.c) | 实现五个调度接口及 `sjf_sched_class` |
| [default_sched.h](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab6/code/kern/schedule/default_sched.h) | 新增调度类和估时设置接口声明 |
| [proc.h](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab6/code/kern/process/proc.h) | 新增 `sjf_estimated_ticks` 字段 |
| [proc.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab6/code/kern/process/proc.c) | 在新进程登记时初始化估时字段 |

所有新增代码均已使用 `// LAB6 CHALLENGE1 SJF 2510718 李东` 标明。

### 实现思路

- 双向链表按入队顺序维护，每次调度遍历选择预计运行时间最短的进程。
- 估时相同时遵循 FIFO 原则。
- 估时为 `0` 表示未指定，排在已指定估时的进程之后。全部未指定时退化为 FIFO。
- 时钟中断不触发抢占，保留已有的主动调度请求。

### 验证结果

| 检查项目 | 结果 |
|---|---|
| RISC-V 独立编译 | ✅ 通过 |
| 3125 组估时组合及平局排序 | ✅ 通过 |
| 连续 10000 次时钟节拍不抢占 | ✅ 通过 |
| 估时更新、清除及进程复用 | ✅ 通过 |
| RR、FIFO 回归测试 | ✅ 通过 |

以上验证在 QEMU 用户模式下独立完成，完整内核仍受其他未完成模块影响。

**默认调度器仍为 RR**，未修改原有 RR、FIFO 实现、评分测试及实验报告。
```


# ***沈弋皓***

## 第一轮：组内合并与模块一

[prompt]

```text
根据小组分工与指导书完成 Lab6。阅读两份成员交接包，保留丙的 RR、FIFO、SJF 和乙的 Stride，核对 Lab6 框架需要从 Lab2～5 补入的位置。完整保留前置代码和课程测试。先整体完成与验收，答辩训练放到后续。

[RELY]
已通过 Lab5 的本地实现作为前置基线。Lab6 提供 sched_class、run_queue、时钟、中断入口和优先级接口。

[GUARANTEE]
合并后支持 RR、Stride、FIFO 和 SJF。保留 Lab6 的 gettime 和设置优先级的系统调用。保留已有 COW 和回收能力。原课程断言按原样运行。

[SPECIFICATION]
alloc_proc 初始化 rq、run_link、time_slice、斜堆节点、stride 和优先级。定时器中断预约下一次事件并增加 ticks，在有当前进程时调用调度类节拍接口。schedule 按状态入队，选中后立即出队，队列空时运行 idle。用构建参数选择调度类。标明模块一的学号。
```

[response]

```text
以李东交接包为 Lab6 骨架合并郑贺文的 Stride，补齐相应前置函数。sys_pgdir 访问的 mm_struct 前向声明不足，补 include vmm.h。四种调度类均能启动，重复切换默认类也通过，课程标准评分 60/60。
```

## 第二轮：补做 Challenge 1 测试与实验归档

[prompt]

```text
给 Challenge 1 补几个可重复的用例，量化比较各策略。跑 QEMU、课程评分和各算法测试，整理报告、提示词、调度流程图、实测数据和截图。

[RELY]
同一个调度框架已经接入 RR、Stride、FIFO、SJF，SJF 有内核层估时接口。课程评测脚本和断言作为基线。

[GUARANTEE]
测试用例可独立复现。报告区分真实用户程序运行与合成工作负载。按相同负载计算各策略的等待、首响应及周转。

[SPECIFICATION]
覆盖长短任务同时到达、短任务稍后到达、估时相等及未知估时。比较完成次序和调度次数，验证非抢占策略不会由 tick 抢占。实际启动 FIFO 和 SJF 跑 hello，再以 priority 对比 RR 和 Stride。
```

[response]

```text
新增 tests/challenge1.sh 与 challenge1.h，在临时副本的 QEMU 中运行实际策略回调。三组负载与四种策略共 12 个组合通过断言。额外验证原版 priority、forktest、cowtest 和内存回收。报告收录测试结果与截图。
```

# ***郑贺文***

## 第一轮：实现并验证 Stride 调度器

[prompt]

```text
任务：完成 kern/schedule/default_sched_stride.c 中的六个函数和 stride_sched_class。
操作要求：阅读 sched.h、proc.h、sched.c 和 skew_heap.h，保留已有调度器与课程测试。在验证副本的 sched_init 中切换到 Stride。
输出要求：给出完整实现、切换方法、make grade 结果和 priority.c 数据分析。
[RELY]
框架初始化进程字段，选中进程后立即将其出队。使用已有斜堆接口和 le2proc。
[GUARANTEE]
堆根、进程所属队列和计数一致，避免重复入队。空队列返回 NULL，时间片耗尽时请求重新调度。
[SPECIFICATION]
用斜堆选择 stride 最小的进程，只给选中进程的 stride 增加 BIG_STRIDE / priority。优先级 0 按 1 处理，步长至少为 1。用 32 位无符号差值处理回绕。检查边界情况和长期调度比例。
```

[response]

```text
已实现比较、初始化、入队、出队、选择和时钟节拍处理，注册 stride_sched_class。BIG_STRIDE 取 0x7FFFFFFF。
make grade 得分 60/60。原版 priority.c 输出 1 2 2 3 3，循环次数随优先级的提高而增加。
```

