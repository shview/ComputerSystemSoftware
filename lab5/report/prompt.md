# ***李东***

## 第一轮：模块四三个函数实现

[prompt]

```text
现在开始 Lab5 实验，我负责模块四，即其余系统调用功能。本轮完成 do_exit()、do_yield() 和 do_kill()。
请先阅读工作区内 Lab5 手册的模块四要求，结合已有进程控制块、地址空间管理、调度与异常返回逻辑理解调用关系，然后补齐以下文件中的 function4：
D:\PERSONAL_FILE\课程学习\大二上\操作系统实验\lab5\code\kern\process\proc.c
我的核心思路是：进程退出时正确处理资源释放、退出状态和父子关系，并与 do_wait() 的等待回收逻辑衔接；主动让出 CPU 时配合已有调度机制；终止指定进程时，通过现有进程管理机制使目标进程在合适的时机退出。注意共享资源的引用计数、关键系统进程的保护，以及状态修改时的中断保护，避免提前释放当前仍在使用的内核栈和进程控制块.
本轮只完成这三个函数，保留已有辅助函数、结构和接口，不修改其他模块、测试或报告。写完后，将对应 function4 注释中的“YOUR CODE”替换为“2510718 李东”，保留注释的其余部分。
```
[response]

```text
已完成 [proc.c 的 function4](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab5/code/kern/process/proc.c:287)，注释已改为 `//lab5 function4 2510718 李东`。仅修改这三个函数所在区域。

- `do_exit()`：先切换内核页表并刷新 TLB，按引用计数释放地址空间；保存退出码、进入僵尸态、唤醒等待的父进程，并将子进程交给 `initproc`。PCB 和内核栈留给 `do_wait()` 回收。
- `do_yield()`：设置 `need_resched`，由异常返回路径触发调度。
- `do_kill()`：设置 `PF_EXITING`，必要时唤醒可中断睡眠的目标，由目标后续执行退出。已保护关键系统进程，并对状态修改加中断保护。

检查结果：代码复核、RISC-V GCC 严格语法检查及目标文件编译均通过。临时副本的整体构建因现有 `default_pmm.c` 缺少 `free_list`、`nr_free` 而失败；`do_wait()` 等依赖也尚未完成，因此未进行运行联调。未补写其他模块，也未修改测试或报告。
```
## 第二轮：cow的实现

[prompt]

```text
接下来完成 Lab5 的 Challenge，实现正确版本的cow机制。
请先阅读 Lab5 实验手册中cow的要求，再结合下面工程里的相关代码完成实现：
D:\PERSONAL_FILE\课程学习\大二上\操作系统实验\lab5\code
我的核心思路是：fork 后让父子进程先共享物理页面，发生写入时再复制需要修改的页面，使双方的修改互不影响。注意区分真正只读的页面，正确处理页面权限、引用计数和退出时的资源回收。
本轮只实现正确版本，先不做dirty cow错误复现。新增代码用“LAB5 CHALLENGE 2510718 李东”注释标明。完成后简要说明实现思路和修改了哪些地方。
```

[response]

```text
已补齐正确版 COW 核心及接入代码，新增代码均标注 `LAB5 CHALLENGE 2510718 李东`，未加入 Dirty COW 复现。

主要修改：

- [proc.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab5/code/kern/process/proc.c:278)：实现 COW 地址空间复制及失败清理，保留 `CLONE_VM` 共享语义。
- [pmm.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab5/code/kern/mm/pmm.c:259)：共享物理页、维护引用计数、刷新 TLB，并修正页表提前释放问题。
- [vmm.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab5/code/kern/mm/vmm.c:206)：实现写缺页分离；单引用时直接恢复写权限，真正只读页拒绝写入；内核写用户缓冲区也遵守 COW。
- [trap.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab5/code/kern/trap/trap.c:114)：接入写缺页处理，成功后重试原指令。同步更新 `mmu.h`、`pmm.h`、`vmm.h`。
- 新增 [独立回归脚本及配套文件](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab5/code/tools/check_cow.py) 和 [cowtest.c](D:/PERSONAL_FILE/课程学习/大二上/操作系统实验/lab5/code/user/cowtest.c)。

**检查结果：**13 组主机回归全部通过；相关 RISC-V 目标文件编译、用户测试独立链接通过。完整构建仍被现有 `default_pmm.c` 缺失项阻断，且 `do_fork()`、异常入口汇编尚未完成，因此尚未进行 QEMU 端到端验证。
```

# ***沈弋皓***

## 第一轮：成员代码审查与保护性整合

[prompt]

```text
现在进行 Lab5，我负责模块一用户态系统调用、前置依赖补齐、双 GDB 分支任务和最终整合测试。

先阅读指导书、小组分工、郑贺文的模块二/三代码包和李东的 COW 代码包，逐文件比较差异，不要直接覆盖。

COW 代码与 pmm、vmm、trap、proc 耦合很高，必须将它作为受保护基线。只在所属标记区和必要前置依赖中修改，不改 COW 函数体、评分脚本和测试来绕过错误。

请先给出两个代码包的差异归属，再整合成可编译的正式源码。
```

[response]

```text
确认郑贺文工程是在李东 COW 基线上新增模块二/三，COW 主体函数没有被覆盖。正式树仍留有 Lab2/3/4 与模块一空缺，成员自带的 integration.patch 只在临时联调目录生效。

已以 COW 版本为基线，保留 copy_range、do_cow_fault、copy_to_user、COW Trap 分发和引用计数实现，接入模块二/三和必要前置接口。
```

## 第二轮：系统调用与 U/S 双态 Trap 返回

[prompt]

```text
在 kern/syscall/syscall.c 和 kern/trap/trap.c 的 lab5 function1 位置实现我负责的用户态系统调用模块，将 YOUR CODE 替换为 2511102。

先阅读 user/libs/syscall.c、libs/unistd.h、trapframe、proc.h 和各 do_* 接口。按 a0 传递调用号、a1-a5 传递参数的约定实现 syscall() 分发及 sys_exit/fork/wait/exec/yield/kill/getpid/putc/pgdir。非法编号返回 -E_INVAL。

exception_handler() 只在 CAUSE_USER_ECALL 路径调用 syscall()，正确前移 epc，避免返回后重复执行 ecall。

同时将 Lab3 RESTORE_ALL 扩展为支持 U 态/S 态返回的版本，正确处理 sscratch、内核栈、用户栈、sstatus、sepc 和寄存器恢复顺序。不改已实现的 COW Trap 分支。
```

[response]

```text
已实现系统调用包装和统一分发，返回值写回 Trapframe.a0。CAUSE_USER_ECALL 先将 epc 增加 4 再进入 syscall()，非法调用号返回 -E_INVAL。

RESTORE_ALL 使用 SPP 判断返回特权级；返回 U 态前将展开后的内核栈顶写入 sscratch，先恢复 sstatus/sepc 和其他通用寄存器，最后恢复 sp，再由 sret 返回。COW 缺页故障分支保持不变。
```

## 第三轮：前置依赖、全量测试与 COW 正误对照

[prompt]

```text
补齐正式 Lab5 中标注的 Lab2/3/4 前置依赖，优先参考 /mnt/e/wsl/OS/oslab/lab4 中已验收的 page_init、PMM、switch_to、schedule 和 proc_run，但只做函数级迁移，不覆盖 Lab5/COW 新增内容。

依次运行普通 make、成员整合脚本的 --integrated 模式、tools/check_cow.py 和课程 make grade。不修改测试来绕过错误。

为报告提供 COW 正确版和错误版证据。错误版必须放在隔离副本，选择一个能体现只读权限绕过的错误，不得污染最终源码。
```

[response]

```text
已补入 page_init、default_pmm_manager、switch_to、schedule、proc_run、时钟中断处理和 U/S 双态 Trap 返回。首次编译发现 free_area 的 static 定义与头文件 extern 冲突，按对外接口修正链接属性后通过。

普通编译通过；hello、proclife、exit、forktest、cowtest 5/5 QEMU 联调通过；13 项 COW 宿主回归通过。

隔离错误版去掉 do_cow_fault() 对 PTE_COW 的硬性检查，稳定复现普通只读页被错认为 COW 的断言失败。错误补丁和日志单独归档，正式内核保持正确版。
```

## 第四轮：双 GDB 跟踪 `ecall` 和 `sret`

[prompt]

```text
按指导书的分支任务使用双 GDB 观察一次用户系统调用的进入和返回。

客体 GDB 需加载 bin/kernel 和对应的 obj/__user_*.out 用户符号，停在内联汇编 ecall 之前；宿主 GDB 附加到带调试符号的 QEMU 4.1.1，对 trans_ecall、helper_raise_exception、riscv_cpu_do_interrupt、trans_sret 和 helper_sret 设置断点。

记录客体 PC、系统调用号、特权级、exception_index、sepc/stvec 和 sret 返回 PC，阅读对应 QEMU 源码，给出 TCG 翻译、异常派发和返回的关键调用路径，并说明与 Lab2 双 GDB 页表调试的关系。
```

[response]

```text
客体用户符号加载后可在 user/libs/syscall.c 中定位 ecall。QEMU 中 ecall 的路径为 trans_ecall -> generate_exception -> helper_raise_exception -> riscv_raise_exception -> cpu_loop_exit_restore -> riscv_cpu_do_interrupt。派发函数根据 U 态和 medeleg 更新 SPIE/SPP/SIE、scause、sepc、stvec 和特权级。

sret 的路径为 trans_sret -> gen_helper_sret -> helper_sret。helper 检查权限、TSR 和 sepc 对齐，从 SPP/SPIE 恢复特权级和中断状态，并返回 sepc。ecall/sret 和 Lab2 访存翻译都经过 TCG；前者使用特权指令 helper，后者在软件 TLB miss 后使用页表遍历 helper。
```

# ***郑贺文***

## 第一轮：创建、加载与复制用户进程

[prompt]

```text
任务：以李东发来的实验五代码包为底稿，对照指导书补齐模块二、三，实现用户程序启动、进程复制、等待和回收。
操作要求：沿用组内实验四的创建流程。保留李东已有的 copy_mm、dup_mmap、copy_range、写故障处理、权限与引用计数逻辑，以及框架测试。甲负责的启动和系统调用依赖只用于隔离联调。
输出要求：交付完整代码、测试用例、实际运行截图、报告 4.2 和 4.3，打包供审核。
[RELY]
使用现有控制块、内核栈、陷阱帧、页表、双向链表和程序镜像符号；沿用现有退出、唤醒、写时复制和状态写回接口。
[GUARANTEE]
第一个用户进程从程序入口进入用户态；父进程取得子编号，子进程返回 0；按权限建立映射，失败时回收已申请资源；等待成功后只回收一次。
[SPECIFICATION]
装载时校验并复制可装载段，零填充，建立用户栈，设置入口与返回特权级。复制时先准备资源和现场，再登记并唤醒。测试数据装载、父子隔离、退出码、重复等待及多个子进程回收。
```

[response]

```text
补齐了从 1 号内核线程创建 2 号用户进程、装载映像和切换到用户态的路径。do_fork 接入现有写时复制，do_wait 支持指定子进程和任意子进程的等待与回收。

增加 proclife 用例与复测脚本。hello、proclife、exit、forktest、cowtest 均在模拟器中通过，原包的 13 项宿主机写时复制回归通过。
```