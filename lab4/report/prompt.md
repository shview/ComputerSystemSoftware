# ***李东***

## 第一轮：上下文切换函数

[prompt]
```text
现在要进行 Lab4 的实验，我负责模块三，即进程调度。本轮先完成上下文切换函数 switch_to()。
你要先仔细阅读工作区内 Lab4 手册的模块三要求，结合已有 struct context 和函数接口理解上下文切换过程，然后补齐以下文件中的 function3：
D:\PERSONAL_FILE\课程学习\大二上\操作系统实验\lab4\code\kern\process\switch.S
我的核心思路是：在线程切换时保存当前线程的执行现场，再恢复目标线程的执行现场，使目标线程能够从自己的上下文继续运行。注意保存与恢复的内容要与已有结构体布局保持一致。
注意，本轮只完成 switch_to()，保留既有结构和接口。写完对应代码后，将上方注释中的“YOUR CODE”替换为“2510718 李东”，保留注释的其余部分。
完成后做可独立进行的汇编检查。如果完整运行受其他模块未完成影响，说明原因即可。最后简要给我解释实现思路、实际验证结果和仍需联调的内容。
```

[response]
```text
已完成 [switch.S](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab4/code/kern/process/switch.S)，仅修改此文件，保留原接口。首行已改为 `//LAB4 function3 2510718 李东`。

- **实现思路**：按结构体顺序，将 `ra`、`sp`、`s0–s11` 保存到 `from`，再从 `to` 恢复，最后通过 `ret` 跳到目标线程保存的执行位置。
- **实际验证**：RISC-V GCC 独立汇编通过；反汇编确认 14 次保存、14 次恢复及 `ret`。编译期检查确认字段偏移为 `0、8、…、104`，结构体大小为 112 字节。
- **待联调**：未进行完整内核运行。进程创建、`cpu_idle()`、`schedule()`、`proc_run()` 及部分 Lab2/3 回填仍未完成；补齐后需验证新线程首次启动和线程切回后的继续执行。
```

## 第二轮：其余三个函数

[prompt]
```text
继续完成 Lab4 的模块三，即进程调度。本轮完成 cpu_idle()、schedule() 和 proc_run()。
你要先仔细阅读工作区内 Lab4 手册的模块三要求，结合已有进程控制块、进程链表和 switch_to() 理解调度流程，然后补齐以下文件中的 function3：
D:\PERSONAL_FILE\课程学习\大二上\操作系统实验\lab4\code\kern\process\proc.c\
实现 cpu_idle() 和 proc_run()。
D:\PERSONAL_FILE\课程学习\大二上\操作系统实验\lab4\code\kern\schedule\sched.c
实现 schedule()。
我的核心思路是：由空闲循环根据调度需求进入调度器，选择下一个可运行线程，再更新当前线程、切换页表，并调用 switch_to() 完成执行现场切换。注意没有合适线程时的处理，以及切换过程中的中断保护和状态一致性，页表切换应符合本实验的 Sv39 要求。
本轮只完成这三个函数，保留其他模块代码、已有辅助函数和接口。写完后，将对应 function3 注释中的“YOUR CODE”替换为“2510718 李东”。
完成后做可独立进行的编译检查。如果完整运行受其他模块未完成影响，说明原因即可。最后给我简要解释实现思路、实际验证结果和仍需联调的内容。
```

[response]
```text
已完成 [proc.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab4/code/kern/process/proc.c) 和 [sched.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab4/code/kern/schedule/sched.c) 的三个函数，两处 `function3` 注释均已署名 `2510718 李东`。其他模块及辅助函数保持不变。

- `cpu_idle()`：循环检测 `need_resched`，需要时调用调度器。
- `schedule()`：在中断保护下轮转查找可运行线程，无合适线程时回退到 `idleproc`；更新运行次数，避免切换到自身。
- `proc_run()`：保护中断状态，更新 `current`，按 Sv39 格式写入 `satp`、刷新 TLB，再调用 `switch_to()`。

**验证结果**：RISC-V 独立编译和可重定位链接通过，启用 `-Werror` 无诊断；反汇编确认页表切换顺序正确。模拟中断与切换接口的调度边界测试 **24/24 通过**。

尚未完整运行内核：模块一、模块二及部分 Lab2/3 回填仍未完成。补齐后需联调线程首次启动、多线程轮转、真实上下文切换及中断状态恢复。
```

# ***沈弋皓***

## 第一轮：虚拟内存页操作

[prompt]

~~~text
先阅读 kern/mm/pmm.c、pmm.h、mmu.h 中与 get_pte、
get_page、Page引用计数、PTE构造和TLB刷新有关的实现，
并阅读 check_pgdir 与 Lab4 PMM 测试代码。

在 kern/mm/pmm.c 的“LAB4 function1 YOUR CODE”标记区域中实现：

1. page_insert
2. page_remove
3. 必要的内部辅助函数 page_remove_pte

需要正确处理以下分支：

1. get_pte 创建页表失败，返回 -E_NO_MEM；
2. 原地址没有映射；
3. 原地址映射到不同物理页；
4. 原地址已经映射到同一个物理页，但权限需要更新；
5. 删除不存在或已经删除的映射。

维护正确的物理页引用次数：删除旧映射时引用减一，
引用变为零时释放物理页。修改或删除PTE后刷新对应TLB项。

只能修改该标记区域，将 YOUR CODE 替换为 2511102。
不得修改 get_pte、测试代码和其他成员负责的模块。
完成后进行编译和测试，不得通过修改测试样例绕过测试。
~~~

[response]

~~~text
已在 pmm.c 的 LAB4 function1 区域实现 page_remove_pte、
page_remove 和 page_insert，并将标记改为 2511102。

实现覆盖了页表创建失败、无旧映射、替换不同物理页、
同页权限更新和重复删除等分支。旧页引用计数在映射撤销时
减一，变为零时释放；同页重映射保持引用计数不变。
PTE修改后调用tlb_invalidate。模块目标文件编译通过，
后续官方PMM注入测试通过。
~~~

## 第二轮：前置实验依赖适配

[prompt]

~~~text
Lab4依赖Lab2和Lab3。前置实验代码位于
/mnt/e/wsl/OS/oslab/lab2 和 /mnt/e/wsl/OS/oslab/lab3。

先搜索Lab4中所有lab2、lab3和未完成标记，只移植实际缺失的
前置实现，不要用旧实验整个目录覆盖Lab4，也不要覆盖已经完成
的LAB4 function1/function2/function3。

补齐物理内存page_init、页面分配器、interrupt_handler、
exception_handler、Trap上下文恢复和入口调用。保留Lab4新增
的VMM、进程结构和forkrets。若头文件或地址宏发生变化，
先比较语义后进行兼容适配，不能删除范围检查或修改测试绕过错误。

完成后执行make clean和make，说明遇到的版本接口差异。
~~~

[response]

~~~text
已从Lab2移植Best-fit物理页管理和page_init，从Lab3移植
中断、异常处理及Trap汇编入口，并保留Lab4的forkrets。

整合时发现Lab4删除了PHYSICAL_MEMORY_END，改为通过
KERNTOP-PHYSICAL_MEMORY_OFFSET计算等价物理上界，
保留原内存范围检查。还补齐了RESTORE_ALL和__alltraps，
避免Trap处理代码被链接器删除。所有前置代码编译通过。
~~~

## 第三轮：三人代码整合与最终测试

[prompt]

~~~text
现在进行Lab4最终整合。

甲负责pmm.c中的page_insert和page_remove；
乙的提交包只合并LAB4 function2中的进程创建与初始化；
丙的提交包只合并LAB4 function3中的调度和上下文切换。
先比较每个压缩包实际修改的文件，不整包覆盖，不改变成员归属。

合并完成后检查kern目录中不存在YOUR CODE、未完成的lab2/lab3
标记和空的汇编入口。依次执行make clean、make、普通make qemu
和make grade。不要修改测试、注入脚本或评分规则。

验证页映射引用计数、idleproc/initproc创建、多个测试线程调度，
并记录普通QEMU中initproc的真实输出。
~~~

[response]

~~~text
三人代码已按标记区合并，没有整包覆盖。普通构建成功生成
kernel和ucore.img；QEMU通过物理内存、页表、SLOB和VMM自检，
实际运行PID 1的initproc并输出Hello world。

官方注入测试结果为：
check PMM OK；
check Process Create OK；
check Schedule OK；
Total Score 30/30。

init_main返回后进入框架预留的do_exit panic，不影响本实验评分。
~~~


# ***郑贺文***

## 第一轮：进程创建及初始化

[prompt]

~~~text
任务：参考实验四指导书，在 kern/process/proc.c 的 LAB4 function2
位置实现 alloc_proc、proc_init、kernel_thread、do_fork、
copy_thread、copy_mm。

操作要求：先阅读 proc.h、线程入口汇编、陷入返回代码及调度接口；
只补齐模块二，标记学号2511170，保留模块三预留区、公共结构、
现有辅助函数和测试。

[RELY]
内核页表和内存分配器已初始化；当前阶段只创建内核线程，
current->mm为空；使用框架现有控制块、链表、栈分配和唤醒接口。

[GUARANTEE]
控制块初值安全，内核栈与陷入帧独立，线程编号唯一；
资源就绪后登记，登记后唤醒；失败释放已分配资源，
不增加线程数量；恢复调用前中断状态。

[SPECIFICATION]
alloc_proc清零控制块，设未初始化状态、编号-1和内核页表基址。
proc_init建立编号0、复用启动栈的idleproc，再创建initproc。
kernel_thread用s0、s1保存函数和参数，设置监管者返回状态及
kernel_thread_entry。do_fork完成上限检查、控制块与内核栈分配、
地址空间处理、现场复制、编号与链表登记、唤醒及失败清理。
copy_thread在新内核栈高端复制陷入帧，a0置零，设置恢复栈及
forkret上下文。copy_mm检查内核线程条件，保持mm为空。

完成后运行官方测试和线程创建边界检查，不修改测试。
~~~

[response]

~~~text
已实现六个函数并保留模块三区域。alloc_proc完成安全初始化；
proc_init建立idleproc和initproc；kernel_thread与copy_thread
构造首次执行现场；do_fork按资源取得顺序创建线程，并在失败时
逆序释放；copy_mm保持内核线程共享内核页表。

名称使用足长字符数组，满足set_proc_name固定长度复制要求。
合并后的官方Process Create测试与完整30/30测试通过。
~~~