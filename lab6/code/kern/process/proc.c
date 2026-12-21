#include <proc.h>
#include <kmalloc.h>
#include <string.h>
#include <sync.h>
#include <pmm.h>
#include <error.h>
#include <sched.h>
#include <elf.h>
#include <vmm.h>
#include <trap.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>

/* ------------- process/thread mechanism design&implementation -------------
(an simplified Linux process/thread mechanism )
introduction:
  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads
for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to
manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).
------------------------------
process state       :     meaning               -- reason
    PROC_UNINIT     :   uninitialized           -- alloc_proc
    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep
    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,
    PROC_ZOMBIE     :   almost dead             -- do_exit

-----------------------------
process state changing:

  alloc_proc                                 RUNNING
      +                                   +--<----<--+
      +                                   + proc_run +
      V                                   +-->---->--+
PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --
                                           A      +                                                           +
                                           |      +--- do_exit --> PROC_ZOMBIE                                +
                                           +                                                                  +
                                           -----------------------wakeup_proc----------------------------------
-----------------------------
process relations
parent:           proc->parent  (proc is children)
children:         proc->cptr    (proc is parent)
older sibling:    proc->optr    (proc is younger sibling)
younger sibling:  proc->yptr    (proc is older sibling)
-----------------------------
related syscall for process:
SYS_exit        : process exit,                           -->do_exit
SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc
SYS_wait        : wait process                            -->do_wait
SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm
SYS_clone       : create child thread                     -->do_fork-->wakeup_proc
SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process
SYS_sleep       : process sleep                           -->do_sleep
SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING
                                                                 -->wakeup_proc-->do_wait-->do_exit
SYS_getpid      : get the process's pid

*/

// the process set's list
list_entry_t proc_list;

#define HASH_SHIFT 10
#define HASH_LIST_SIZE (1 << HASH_SHIFT)
#define pid_hashfn(x) (hash32(x, HASH_SHIFT))

// has list for process set based on pid
static list_entry_t hash_list[HASH_LIST_SIZE];

// idle proc
struct proc_struct *idleproc = NULL;
// init proc
struct proc_struct *initproc = NULL;
// current proc
struct proc_struct *current = NULL;

static int nr_process = 0;

void kernel_thread_entry(void);
void forkrets(struct trapframe *tf);
void switch_to(struct context *from, struct context *to);

//lab5 function2 2511170 update alloc_proc
static struct proc_struct *alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));
    if (proc != NULL) {
        memset(proc, 0, sizeof(*proc));
        proc->state = PROC_UNINIT;
        proc->pid = -1;
        proc->pgdir = boot_pgdir_pa;
        list_init(&proc->list_link);
        list_init(&proc->hash_link);
        //lab6 function1-1 2511102 update alloc_proc
        proc->rq = NULL;
        list_init(&proc->run_link);
        proc->time_slice = 0;
        skew_heap_init(&proc->lab6_run_pool);
        proc->lab6_stride = 0;
        proc->lab6_priority = 1;
        proc->sjf_estimated_ticks = 0;
    }
    return proc;
}



// set_proc_name - set the name of proc
char *
set_proc_name(struct proc_struct *proc, const char *name)
{
    memset(proc->name, 0, sizeof(proc->name));
    return memcpy(proc->name, name, PROC_NAME_LEN);
}

// get_proc_name - get the name of proc
char *
get_proc_name(struct proc_struct *proc)
{
    static char name[PROC_NAME_LEN + 1];
    memset(name, 0, sizeof(name));
    return memcpy(name, proc->name, PROC_NAME_LEN);
}

// set_links - set the relation links of process
static void
set_links(struct proc_struct *proc)
{
    list_add(&proc_list, &(proc->list_link));
    proc->yptr = NULL;
    if ((proc->optr = proc->parent->cptr) != NULL)
    {
        proc->optr->yptr = proc;
    }
    proc->parent->cptr = proc;
    nr_process++;
}

// remove_links - clean the relation links of process
static void
remove_links(struct proc_struct *proc)
{
    list_del(&(proc->list_link));
    if (proc->optr != NULL)
    {
        proc->optr->yptr = proc->yptr;
    }
    if (proc->yptr != NULL)
    {
        proc->yptr->optr = proc->optr;
    }
    else
    {
        proc->parent->cptr = proc->optr;
    }
    nr_process--;
}

// get_pid - alloc a unique pid for process
static int
get_pid(void)
{
    static_assert(MAX_PID > MAX_PROCESS);
    struct proc_struct *proc;
    list_entry_t *list = &proc_list, *le;
    static int next_safe = MAX_PID, last_pid = MAX_PID;
    if (++last_pid >= MAX_PID)
    {
        last_pid = 1;
        goto inside;
    }
    if (last_pid >= next_safe)
    {
    inside:
        next_safe = MAX_PID;
    repeat:
        le = list;
        while ((le = list_next(le)) != list)
        {
            proc = le2proc(le, list_link);
            if (proc->pid == last_pid)
            {
                if (++last_pid >= next_safe)
                {
                    if (last_pid >= MAX_PID)
                    {
                        last_pid = 1;
                    }
                    next_safe = MAX_PID;
                    goto repeat;
                }
            }
            else if (proc->pid > last_pid && next_safe > proc->pid)
            {
                next_safe = proc->pid;
            }
        }
    }
    return last_pid;
}



// forkret -- the first kernel entry point of a new thread/process
// NOTE: the addr of forkret is setted in copy_thread function
//       after switch_to, the current proc will execute here.
static void
forkret(void)
{
    forkrets(current->tf);
}

// hash_proc - add proc into proc hash_list
static void
hash_proc(struct proc_struct *proc)
{
    list_add(hash_list + pid_hashfn(proc->pid), &(proc->hash_link));
}

// unhash_proc - delete proc from proc hash_list
static void
unhash_proc(struct proc_struct *proc)
{
    list_del(&(proc->hash_link));
}

// find_proc - find proc frome proc hash_list according to pid
struct proc_struct *
find_proc(int pid)
{
    if (0 < pid && pid < MAX_PID)
    {
        list_entry_t *list = hash_list + pid_hashfn(pid), *le = list;
        while ((le = list_next(le)) != list)
        {
            struct proc_struct *proc = le2proc(le, hash_link);
            if (proc->pid == pid)
            {
                return proc;
            }
        }
    }
    return NULL;
}


// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack
//lab5 function2 2511170 update kernel_thread
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    struct trapframe tf;
    memset(&tf, 0, sizeof(tf));
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;
    tf.status = (read_csr(sstatus) | SSTATUS_SPP | SSTATUS_SPIE)
                & ~SSTATUS_SIE;
    tf.epc = (uintptr_t)kernel_thread_entry;
    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}



static int
setup_kstack(struct proc_struct *proc)
{
    struct Page *page = alloc_pages(KSTACKPAGE);
    if (page != NULL)
    {
        proc->kstack = (uintptr_t)page2kva(page);
        return 0;
    }
    return -E_NO_MEM;
}

// put_kstack - free the memory space of process kernel stack
static void
put_kstack(struct proc_struct *proc)
{
    free_pages(kva2page((void *)(proc->kstack)), KSTACKPAGE);
}

// setup_pgdir - alloc one page as PDT
static int
setup_pgdir(struct mm_struct *mm)
{
    struct Page *page;
    if ((page = alloc_page()) == NULL)
    {
        return -E_NO_MEM;
    }
    pde_t *pgdir = page2kva(page);
    memcpy(pgdir, boot_pgdir_va, PGSIZE);

    mm->pgdir = pgdir;
    return 0;
}

// put_pgdir - free the memory space of PDT
static void
put_pgdir(struct mm_struct *mm)
{
    free_page(kva2page(mm->pgdir));
}



//lab5 function3 2511170 update copy_mm
// LAB5 CHALLENGE 2510718 李东
static int
copy_mm(uint32_t clone_flags, struct proc_struct *proc)
{
    struct mm_struct *oldmm = current->mm, *mm;
    if (oldmm == NULL)
    {
        return 0;
    }

    if (clone_flags & CLONE_VM)
    {
        // Threads explicitly sharing an mm keep the same page table.
        mm = oldmm;
    }
    else
    {
        int ret = -E_NO_MEM;
        if ((mm = mm_create()) == NULL)
        {
            return ret;
        }
        if ((ret = setup_pgdir(mm)) != 0)
        {
            mm_destroy(mm);
            return ret;
        }
        lock_mm(oldmm);
        ret = dup_mmap(mm, oldmm);
        unlock_mm(oldmm);
        if (ret != 0)
        {
            // Reclaim partial child mappings, including empty page tables.
            // Parent COW pages with one reference are restored on their next write.
            exit_mmap(mm);
            put_pgdir(mm);
            mm_destroy(mm);
            return ret;
        }
    }

    bool intr_flag;
    local_intr_save(intr_flag);
    mm_count_inc(mm);
    proc->mm = mm;
    proc->pgdir = PADDR(mm->pgdir);
    local_intr_restore(intr_flag);
    return 0;
}



//lab5 function2 2511170
static void copy_thread(struct proc_struct *proc, uintptr_t esp,
                        struct trapframe *tf)
{
    // 陷入现场放在新线程自己的内核栈顶，不能保存临时变量的地址。
    proc->tf = (struct trapframe *)(proc->kstack + KSTACKSIZE) - 1;
    *proc->tf = *tf;
    proc->tf->gpr.a0 = 0;
    proc->tf->gpr.sp = esp != 0 ? esp : (uintptr_t)proc->tf;
    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)proc->tf;
}

//lab5 function3 2511170


int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)
{
    if (nr_process >= MAX_PROCESS)
        return -E_NO_FREE_PROC;
    struct proc_struct *proc = alloc_proc();
    if (proc == NULL)
        return -E_NO_MEM;
    proc->parent = current;
    int ret = setup_kstack(proc);
    if (ret != 0) {
        kfree(proc);
        return ret;
    }
    ret = copy_mm(clone_flags, proc);
    if (ret != 0) {
        put_kstack(proc);
        kfree(proc);
        return ret;
    }
    copy_thread(proc, stack, tf);
    bool intr_flag;
    local_intr_save(intr_flag);
    proc->pid = get_pid();
    hash_proc(proc);
    set_links(proc);
    wakeup_proc(proc);
    int pid = proc->pid;
    local_intr_restore(intr_flag);
    return pid;
}

//lab5 function4 2510718 李东
int
do_exit(int error_code)
{
    if (current == idleproc || current == initproc)
    {
        panic("idleproc or initproc cannot exit.\n");
    }

    bool intr_flag;
    local_intr_save(intr_flag);
    {
        struct mm_struct *mm = current->mm;
        if (mm != NULL)
        {
            // Stop using the user page table before releasing its last reference.
            current->pgdir = boot_pgdir_pa;
            lsatp(boot_pgdir_pa);
            flush_tlb();
            if (mm_count_dec(mm) == 0)
            {
                exit_mmap(mm);
                put_pgdir(mm);
                mm_destroy(mm);
            }
            current->mm = NULL;
        }

        current->exit_code = error_code;
        current->wait_state = 0;
        current->state = PROC_ZOMBIE;

        struct proc_struct *proc = current->parent;
        if (proc->wait_state == WT_CHILD)
        {
            wakeup_proc(proc);
        }

        // Adopt children without changing the global process list or count.
        while ((proc = current->cptr) != NULL)
        {
            current->cptr = proc->optr;
            if (current->cptr != NULL)
            {
                current->cptr->yptr = NULL;
            }
            proc->parent = initproc;
            proc->yptr = NULL;
            proc->optr = initproc->cptr;
            if (proc->optr != NULL)
            {
                proc->optr->yptr = proc;
            }
            initproc->cptr = proc;

            if (proc->state == PROC_ZOMBIE && initproc->wait_state == WT_CHILD)
            {
                wakeup_proc(initproc);
            }
        }
    }
    local_intr_restore(intr_flag);

    // do_wait will unlink and free the PCB and kernel stack after we switch away.
    schedule();
    panic("do_exit returned.\n");
}

int
do_yield(void)
{
    bool intr_flag;
    local_intr_save(intr_flag);
    current->need_resched = 1;
    local_intr_restore(intr_flag);
    return 0;
}

int
do_kill(int pid)
{
    int ret = -E_INVAL;
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        struct proc_struct *proc = find_proc(pid);
        if (proc != NULL && proc != idleproc && proc != initproc)
        {
            ret = -E_KILLED;
            if (!(proc->flags & PF_EXITING) && proc->state != PROC_ZOMBIE)
            {
                // The target handles this flag in trap return or after do_wait.
                proc->flags |= PF_EXITING;
                if (proc->state == PROC_SLEEPING &&
                    (proc->wait_state & WT_INTERRUPTED))
                {
                    wakeup_proc(proc);
                }
                ret = 0;
            }
        }
    }
    local_intr_restore(intr_flag);
    return ret;
}


#define __KERNEL_EXECVE(name, binary, size) ({           \
    cprintf("kernel_execve: pid = %d, name = \"%s\".\n", \
            current->pid, name);                         \
    kernel_execve(name, binary, (size_t)(size));         \
})

#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})

#define __KERNEL_EXECVE2(x, xstart, xsize) ({   \
    extern unsigned char xstart[], xsize[];     \
    __KERNEL_EXECVE(#x, xstart, (size_t)xsize); \
})

#define KERNEL_EXECVE2(x, xstart, xsize) __KERNEL_EXECVE2(x, xstart, xsize)


// For lab6, set the process's priority (bigger value will get more CPU time)
void lab6_set_priority(uint32_t priority)
{
    cprintf("set priority to %d\n", priority);
    if (priority == 0)
        current->lab6_priority = 1;
    else
        current->lab6_priority = priority;
}

//lab5 function2 2511170
static int map_load_segment(struct mm_struct *mm, const struct proghdr *ph,
                            const unsigned char *image)
{
    uint32_t flags = 0, perm = PTE_U;
    if (ph->p_flags & ELF_PF_R) { flags |= VM_READ; perm |= PTE_R; }
    if (ph->p_flags & ELF_PF_W) { flags |= VM_WRITE | VM_READ; perm |= PTE_W | PTE_R; }
    if (ph->p_flags & ELF_PF_X) { flags |= VM_EXEC; perm |= PTE_X; }
    if (flags == 0)
        return -E_INVAL_ELF;
    int ret = mm_map(mm, ph->p_va, ph->p_memsz, flags, NULL);
    if (ret != 0)
        return ret;

    uintptr_t file_end = ph->p_va + ph->p_filesz;
    uintptr_t mem_end = ph->p_va + ph->p_memsz;
    for (uintptr_t va = ROUNDDOWN(ph->p_va, PGSIZE); va < mem_end; va += PGSIZE) {
        struct Page *page = pgdir_alloc_page(mm->pgdir, va, perm);
        if (page == NULL)
            return -E_NO_MEM;
        unsigned char *dst = page2kva(page);
        memset(dst, 0, PGSIZE);
        uintptr_t first = va > ph->p_va ? va : ph->p_va;
        uintptr_t last = va + PGSIZE < file_end ? va + PGSIZE : file_end;
        if (first < last)
            memcpy(dst + (first - va), image + ph->p_offset + (first - ph->p_va), last - first);
    }
    return 0;
}

static int load_icode(unsigned char *binary, size_t size)
{
    struct elfhdr elf;
    if (size < sizeof(elf))
        return -E_INVAL_ELF;
    memcpy(&elf, binary, sizeof(elf));
    if (elf.e_magic != ELF_MAGIC || elf.e_elf[0] != 2 || elf.e_elf[1] != 1 ||
        elf.e_machine != 243 || elf.e_type != 2 || elf.e_phentsize != sizeof(struct proghdr) ||
        elf.e_phoff > size || elf.e_phnum > (size - elf.e_phoff) / sizeof(struct proghdr))
        return -E_INVAL_ELF;
    struct mm_struct *mm = mm_create();
    if (mm == NULL)
        return -E_NO_MEM;
    int ret = setup_pgdir(mm);
    if (ret != 0) {
        mm_destroy(mm);
        return ret;
    }
    bool have_entry = 0;
    uintptr_t next_page = USERBASE;
    for (unsigned int i = 0; i < elf.e_phnum; i++) {
        struct proghdr ph;
        memcpy(&ph, binary + elf.e_phoff + i * sizeof(ph), sizeof(ph));
        if (ph.p_type != ELF_PT_LOAD)
            continue;
        ret = -E_INVAL_ELF;
        if (ph.p_filesz > ph.p_memsz || ph.p_offset > size || ph.p_filesz > size - ph.p_offset)
            goto fail;
        if (ph.p_memsz == 0)
            continue;
        if (ph.p_va < next_page || ph.p_va >= USTACKTOP - USTACKSIZE ||
            ph.p_memsz > USTACKTOP - USTACKSIZE - ph.p_va)
            goto fail;
        next_page = ROUNDUP(ph.p_va + ph.p_memsz, PGSIZE);
        ret = map_load_segment(mm, &ph, binary);
        if (ret != 0)
            goto fail;
        if ((ph.p_flags & ELF_PF_X) && elf.e_entry >= ph.p_va &&
            elf.e_entry < ph.p_va + ph.p_memsz)
            have_entry = 1;
    }
    if (!have_entry) {
        ret = -E_INVAL_ELF;
        goto fail;
    }
    uintptr_t bottom = USTACKTOP - USTACKSIZE;
    ret = mm_map(mm, bottom, USTACKSIZE, VM_STACK | VM_READ | VM_WRITE, NULL);
    if (ret != 0)
        goto fail;
    // Keep the bottom page unmapped as the stack guard.
    for (uintptr_t va = bottom + PGSIZE; va < USTACKTOP; va += PGSIZE) {
        struct Page *page = pgdir_alloc_page(mm->pgdir, va, PTE_U | PTE_R | PTE_W);
        if (page == NULL) {
            ret = -E_NO_MEM;
            goto fail;
        }
        memset(page2kva(page), 0, PGSIZE);
    }
    mm_count_inc(mm);
    current->mm = mm;
    current->pgdir = PADDR(mm->pgdir);
    lsatp(current->pgdir);
    flush_tlb();
    asm volatile("fence.i" ::: "memory");

    struct trapframe *tf = current->tf;
    memset(tf, 0, sizeof(*tf));
    tf->gpr.sp = USTACKTOP;
    tf->epc = elf.e_entry;
    tf->status = (read_csr(sstatus) | SSTATUS_SPIE) & ~(SSTATUS_SPP | SSTATUS_SIE);
    return 0;
fail:
    exit_mmap(mm);
    put_pgdir(mm);
    mm_destroy(mm);
    return ret;
}

// Validate both the virtual region and its physical mapping before reading.
static bool readable_buffer(struct mm_struct *mm, const void *buf, size_t len)
{
    uintptr_t start = (uintptr_t)buf;
    if (!user_mem_check(mm, start, len, 0))
        return 0;
    if (mm != NULL) {
        for (uintptr_t va = ROUNDDOWN(start, PGSIZE); va < start + len; va += PGSIZE) {
            pte_t *pte = get_pte(mm->pgdir, va, 0);
            if (pte == NULL || (*pte & (PTE_V | PTE_U | PTE_R)) != (PTE_V | PTE_U | PTE_R))
                return 0;
        }
    }
    return 1;
}

int do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
{
    struct mm_struct *old = current->mm;
    char local_name[PROC_NAME_LEN + 1] = {0};
    struct Page *staging = NULL;
    size_t n = 0;
    if (len > PROC_NAME_LEN)
        len = PROC_NAME_LEN;
    lock_mm(old);
    if ((len && !readable_buffer(old, name, len)) || !readable_buffer(old, binary, size)) {
        unlock_mm(old);
        return -E_INVAL;
    }
    if (len)
        memcpy(local_name, name, len);
    if (old != NULL) {
        n = ROUNDUP(size, PGSIZE) / PGSIZE;
        staging = alloc_pages(n);
        if (staging == NULL) {
            unlock_mm(old);
            return -E_NO_MEM;
        }
        memcpy(page2kva(staging), binary, size);
        binary = page2kva(staging);
    }
    unlock_mm(old);
    if (old != NULL) {
        current->mm = NULL;
        current->pgdir = boot_pgdir_pa;
        lsatp(boot_pgdir_pa);
        flush_tlb();
        if (mm_count_dec(old) == 0) {
            exit_mmap(old);
            put_pgdir(old);
            mm_destroy(old);
        }
    }
    int ret = load_icode(binary, size);
    if (staging != NULL)
        free_pages(staging, n);
    if (ret != 0)
        return do_exit(ret);
    set_proc_name(current, local_name);
    return 0;
}

static int kernel_execve(const char *name, unsigned char *binary, size_t size)
{
    // copy_thread reserved this frame above the bootstrap thread's C stack.
    current->tf = (struct trapframe *)(current->kstack + KSTACKSIZE) - 1;
    int ret = do_execve(name, strlen(name), binary, size);
    if (ret == 0)
        forkrets(current->tf);
    return ret;
}

static int user_main(void *arg)
{
#ifdef TEST
    return KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE);
#else
    return KERNEL_EXECVE(hello);
#endif
}

int do_wait(int pid, int *code_store)
{
    if (pid < 0)
        return -E_BAD_PROC;
    if (code_store != NULL && !user_mem_check(current->mm, (uintptr_t)code_store,
                                              sizeof(*code_store), 1))
        return -E_INVAL;
    for (;;) {
        bool intr_flag;
        local_intr_save(intr_flag);
        bool has_child = 0;
        for (struct proc_struct *p = current->cptr; p != NULL; p = p->optr) {
            if (pid != 0 && p->pid != pid)
                continue;
            has_child = 1;
            if (p->state != PROC_ZOMBIE)
                continue;
            if (code_store != NULL &&
                !copy_to_user(current->mm, code_store, &p->exit_code, sizeof(*code_store))) {
                local_intr_restore(intr_flag);
                return -E_INVAL;
            }
            unhash_proc(p);
            remove_links(p);
            local_intr_restore(intr_flag);
            put_kstack(p);
            kfree(p);
            return 0;
        }
        if (!has_child) {
            local_intr_restore(intr_flag);
            return -E_BAD_PROC;
        }
        if (current->flags & PF_EXITING) {
            local_intr_restore(intr_flag);
            return do_exit(-E_KILLED);
        }
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        local_intr_restore(intr_flag);
        schedule();
        if (current->flags & PF_EXITING)
            return do_exit(-E_KILLED);
    }
}

static int init_main(void *arg)
{
    size_t free_before = available_kernel_bytes();
    int pid = kernel_thread(user_main, NULL, 0);
    if (pid < 0)
        panic("cannot create user_main: %d", pid);
    while (do_wait(0, NULL) == 0) { }
    assert(current->cptr == NULL && nr_process == 2);
    cprintf("all user-mode processes have quit.\n");
    size_t free_after = available_kernel_bytes();
    cprintf("available bytes before/after: %lu/%lu\n", free_before, free_after);
    assert(free_before == free_after);
    cprintf("init check memory pass.\n");
    for (;;) {
        current->state = PROC_SLEEPING;
        schedule();
    }
}

void proc_init(void)
{
    list_init(&proc_list);
    for (int i = 0; i < HASH_LIST_SIZE; i++) {
        list_init(&hash_list[i]);
    }
    idleproc = alloc_proc();
    if (idleproc == NULL) {
        panic("cannot allocate idleproc.\n");
    }
    idleproc->pid = 0;
    idleproc->state = PROC_RUNNABLE;
    idleproc->kstack = (uintptr_t)bootstack;
    idleproc->need_resched = 1;
    // set_proc_name 固定复制 PROC_NAME_LEN 字节，使用足长的数组。
    const char idle_name[PROC_NAME_LEN + 1] = "idle";
    set_proc_name(idleproc, idle_name);
    nr_process++;
    current = idleproc;

    int pid = kernel_thread(init_main, "Hello world!!", 0);
    if (pid <= 0 || (initproc = find_proc(pid)) == NULL) {
        panic("cannot create initproc.\n");
    }
    const char init_name[PROC_NAME_LEN + 1] = "init";
    set_proc_name(initproc, init_name);
}

//LAB4 function3 2510718 李东
void
cpu_idle(void)
{
    while (1)
    {
        if (current->need_resched)
        {
            schedule();
        }
    }
}

void
proc_run(struct proc_struct *proc)
{
    if (proc != current)
    {
        bool intr_flag;
        local_intr_save(intr_flag);
        {
            struct proc_struct *prev = current;
            current = proc;
            write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                                (proc->pgdir >> RISCV_PGSHIFT));
            flush_tlb();
            switch_to(&prev->context, &proc->context);
        }
        local_intr_restore(intr_flag);
    }
}
