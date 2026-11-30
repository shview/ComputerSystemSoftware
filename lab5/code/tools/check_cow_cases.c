/* LAB5 CHALLENGE 2510718 李东
 * Regression cases execute the real extracted kernel functions.
 */
#define TEST_VA ((uintptr_t)0x00800000)
#define RW_FLAGS (VM_READ | VM_WRITE)
#define RW_PTE (PTE_U | PTE_R | PTE_W)

static struct mm_struct *new_mm(void)
{
    struct mm_struct *mm = mm_create();
    struct Page *root = alloc_page();
    assert(mm != NULL && root != NULL);
    mm->pgdir = page2kva(root);
    memset(mm->pgdir, 0, PGSIZE);
    return mm;
}

static void add_region(struct mm_struct *mm, uintptr_t va, size_t length, int flags)
{
    assert(mm_map(mm, va, length, flags, NULL) == 0);
}

static struct Page *map_page(struct mm_struct *mm, uintptr_t va, int perm, int byte)
{
    struct Page *page = alloc_page();
    assert(page != NULL);
    memset(page2kva(page), byte, PGSIZE);
    assert(page_insert(mm->pgdir, page, va, perm) == 0);
    return page;
}

static pte_t entry(struct mm_struct *mm, uintptr_t va)
{
    pte_t *ptep = get_pte(mm->pgdir, va, false);
    assert(ptep != NULL);
    return *ptep;
}

static unsigned char *data_at(struct mm_struct *mm, uintptr_t va)
{
    struct Page *page = get_page(mm->pgdir, va, NULL);
    assert(page != NULL);
    return (unsigned char *)page2kva(page) + PGOFF(va);
}

static void destroy_mm(struct mm_struct *mm)
{
    assert(mm_count(mm) == 0);
    exit_mmap(mm);
    for (size_t i = 0; i < NPDEENTRY; ++i)
        assert(mm->pgdir[i] == 0);
    free_page(kva2page(mm->pgdir));
    mm_destroy(mm);
}

static void clean_case(const char *name)
{
    assert(live_pages == 0 && live_heap == 0 && irq_enabled);
    assert(page_budget == -1 && heap_budget == -1);
    printf("PASS %s\n", name);
}

static void test_fork_isolation(void)
{
    struct mm_struct *parent = new_mm(), *child = new_mm();
    add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
    struct Page *shared = map_page(parent, TEST_VA, RW_PTE, 0x21);
    size_t flush_before = tlb_flushes;
    assert(dup_mmap(child, parent) == 0);
    assert(get_page(child->pgdir, TEST_VA, NULL) == shared);
    assert(page_ref(shared) == 2 && tlb_flushes > flush_before);
    assert((entry(parent, TEST_VA) & (PTE_W | PTE_COW)) == PTE_COW);
    assert((entry(child, TEST_VA) & (PTE_W | PTE_COW)) == PTE_COW);
    assert(do_cow_fault(child, TEST_VA + 7) == 0);
    assert(get_page(child->pgdir, TEST_VA, NULL) != shared);
    assert(*data_at(child, TEST_VA + 7) == 0x21);
    *data_at(child, TEST_VA + 7) = 0x52;
    assert(*data_at(parent, TEST_VA + 7) == 0x21);
    size_t calls = alloc_calls;
    assert(do_cow_fault(parent, TEST_VA) == 0);
    assert(alloc_calls == calls && get_page(parent->pgdir, TEST_VA, NULL) == shared);
    *data_at(parent, TEST_VA + 7) = 0x73;
    assert(*data_at(child, TEST_VA + 7) == 0x52);
    destroy_mm(parent);
    destroy_mm(child);
    clean_case("parent/child isolation and exclusive-page fast path");
}

static void test_readonly(void)
{
    struct mm_struct *parent = new_mm(), *child = new_mm();
    add_region(parent, TEST_VA, PGSIZE, VM_READ | VM_EXEC);
    add_region(parent, TEST_VA + PGSIZE, PGSIZE, RW_FLAGS);
    struct Page *text = map_page(parent, TEST_VA, PTE_U | PTE_R | PTE_X, 0x35);
    struct Page *protected = map_page(parent, TEST_VA + PGSIZE, PTE_U | PTE_R, 0x46);
    assert(dup_mmap(child, parent) == 0);
    assert(!(entry(child, TEST_VA) & (PTE_W | PTE_COW)));
    assert(!(entry(child, TEST_VA + PGSIZE) & (PTE_W | PTE_COW)));
    pte_t before = entry(child, TEST_VA + PGSIZE);
    assert(do_cow_fault(child, TEST_VA) != 0);
    assert(do_cow_fault(child, TEST_VA + PGSIZE) != 0);
    unsigned char byte = 0x99;
    assert(!copy_to_user(child, (void *)TEST_VA, &byte, 1));
    assert(!copy_to_user(child, (void *)(TEST_VA + PGSIZE), &byte, 1));
    assert(entry(child, TEST_VA + PGSIZE) == before);
    assert(page_ref(text) == 2 && page_ref(protected) == 2);
    assert(*data_at(child, TEST_VA) == 0x35);
    assert(*data_at(child, TEST_VA + PGSIZE) == 0x46);
    destroy_mm(child);
    destroy_mm(parent);
    clean_case("real read-only mappings never acquire write permission");
}

static void test_generations_and_exit(void)
{
    struct mm_struct *parent = new_mm(), *child = new_mm(), *grandchild = new_mm();
    add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
    struct Page *shared = map_page(parent, TEST_VA, RW_PTE, 0x17);
    assert(dup_mmap(child, parent) == 0);
    assert(dup_mmap(grandchild, child) == 0);
    assert(page_ref(shared) == 3);
    assert(entry(grandchild, TEST_VA) & PTE_COW);
    destroy_mm(parent);
    assert(page_ref(shared) == 2 && *data_at(grandchild, TEST_VA) == 0x17);
    assert(do_cow_fault(grandchild, TEST_VA) == 0);
    *data_at(grandchild, TEST_VA) = 0x28;
    assert(page_ref(shared) == 1 && *data_at(child, TEST_VA) == 0x17);
    destroy_mm(child);
    assert(*data_at(grandchild, TEST_VA) == 0x28);
    destroy_mm(grandchild);
    clean_case("multi-generation COW and final-reference reclamation");
}

static void test_oom(void)
{
    struct mm_struct *parent = new_mm(), *child = new_mm();
    add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
    struct Page *shared = map_page(parent, TEST_VA, RW_PTE, 0x31);
    assert(dup_mmap(child, parent) == 0);
    pte_t before_parent = entry(parent, TEST_VA), before_child = entry(child, TEST_VA);
    size_t before_pages = live_pages;
    page_budget = 0;
    assert(do_cow_fault(child, TEST_VA) == -E_NO_MEM);
    unsigned char byte = 0x88;
    assert(!copy_to_user(child, (void *)TEST_VA, &byte, 1));
    assert(entry(parent, TEST_VA) == before_parent && entry(child, TEST_VA) == before_child);
    assert(page_ref(shared) == 2 && live_pages == before_pages);
    assert(*data_at(child, TEST_VA) == 0x31 && irq_enabled);
    page_budget = -1;
    assert(do_cow_fault(child, TEST_VA) == 0);
    destroy_mm(child);
    destroy_mm(parent);
    clean_case("allocation failure preserves mapping, contents and references");
}

static void test_copyout(void)
{
    struct mm_struct *parent = new_mm(), *child = new_mm();
    add_region(parent, TEST_VA, 2 * PGSIZE, RW_FLAGS);
    map_page(parent, TEST_VA, RW_PTE, 0x41);
    map_page(parent, TEST_VA + PGSIZE, RW_PTE, 0x42);
    assert(dup_mmap(child, parent) == 0);
    const unsigned char bytes[] = {1, 2, 3, 4, 5, 6};
    uintptr_t start = TEST_VA + PGSIZE - 3;
    assert(copy_to_user(child, (void *)start, bytes, sizeof(bytes)));
    assert(memcmp(data_at(child, start), bytes, 3) == 0);
    assert(memcmp(data_at(child, TEST_VA + PGSIZE), bytes + 3, 3) == 0);
    for (size_t i = 0; i < 3; ++i)
    {
        assert(*data_at(parent, start + i) == 0x41);
        assert(*data_at(parent, TEST_VA + PGSIZE + i) == 0x42);
    }
    assert(!(entry(child, TEST_VA) & PTE_COW));
    assert(!(entry(child, TEST_VA + PGSIZE) & PTE_COW));
    destroy_mm(parent);
    destroy_mm(child);
    clean_case("kernel copy_to_user resolves COW across page boundaries");
}

static void test_failed_fork_cleanup(void)
{
    for (int budget = 0; budget < 3; ++budget)
    {
        struct mm_struct *parent = new_mm(), *child = new_mm();
        add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
        add_region(parent, TEST_VA + PTSIZE, PGSIZE, RW_FLAGS);
        struct Page *first = map_page(parent, TEST_VA, RW_PTE, 0x11);
        struct Page *second = map_page(parent, TEST_VA + PTSIZE, RW_PTE, 0x22);
        size_t baseline = live_pages;
        page_budget = budget;
        assert(dup_mmap(child, parent) == -E_NO_MEM);
        page_budget = -1;
        destroy_mm(child);
        assert(live_pages == baseline - 1);
        assert(page_ref(first) == 1 && page_ref(second) == 1);
        destroy_mm(parent);
    }
    clean_case("failed fork frees partial mappings and empty page tables");
}

static void test_failed_vma_allocation(void)
{
    for (int budget = 0; budget < 2; ++budget)
    {
        struct mm_struct *parent = new_mm(), *child = new_mm();
        add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
        add_region(parent, TEST_VA + PTSIZE, PGSIZE, RW_FLAGS);
        struct Page *first = map_page(parent, TEST_VA, RW_PTE, 0x13);
        struct Page *second = map_page(parent, TEST_VA + PTSIZE, RW_PTE, 0x24);
        size_t pages_before = live_pages, heap_before = live_heap;
        heap_budget = budget;
        assert(dup_mmap(child, parent) == -E_NO_MEM);
        heap_budget = -1;
        destroy_mm(child);
        assert(live_pages == pages_before - 1 && live_heap == heap_before - 1);
        assert(page_ref(first) == 1 && page_ref(second) == 1);
        assert(*data_at(parent, TEST_VA) == 0x13);
        assert(*data_at(parent, TEST_VA + PTSIZE) == 0x24);
        destroy_mm(parent);
    }
    clean_case("failed VMA allocation unwinds partial fork state");
}

static void test_partial_exit_range(void)
{
    struct mm_struct *mm = new_mm();
    add_region(mm, TEST_VA, PGSIZE, RW_FLAGS);
    add_region(mm, TEST_VA + PTSIZE, PGSIZE, RW_FLAGS);
    map_page(mm, TEST_VA, RW_PTE, 0x55);
    struct Page *survivor = map_page(mm, TEST_VA + PTSIZE, RW_PTE, 0x66);
    unmap_range(mm->pgdir, TEST_VA, TEST_VA + PGSIZE);
    exit_range(mm->pgdir, TEST_VA, TEST_VA + PGSIZE);
    assert(mm->pgdir[PDX1(TEST_VA)] & PTE_V);
    assert(get_page(mm->pgdir, TEST_VA + PTSIZE, NULL) == survivor);
    assert(*data_at(mm, TEST_VA + PTSIZE) == 0x66);
    destroy_mm(mm);
    clean_case("partial exit_range preserves page tables outside its range");
}

static void test_eager_copy(void)
{
    struct mm_struct *parent = new_mm(), *child = new_mm();
    add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
    add_region(child, TEST_VA, PGSIZE, RW_FLAGS);
    struct Page *source = map_page(parent, TEST_VA, RW_PTE, 0x77);
    assert(copy_range(child->pgdir, parent->pgdir, TEST_VA, TEST_VA + PGSIZE, false) == 0);
    assert(get_page(child->pgdir, TEST_VA, NULL) != source && page_ref(source) == 1);
    assert(entry(parent, TEST_VA) & PTE_W);
    assert(entry(child, TEST_VA) & PTE_W);
    assert(*data_at(child, TEST_VA) == 0x77);
    destroy_mm(parent);
    destroy_mm(child);
    clean_case("explicit private-copy mode retains independent writable pages");
}

static void test_eager_copy_of_cow(void)
{
    struct mm_struct *parent = new_mm(), *child = new_mm(), *private = new_mm();
    add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
    add_region(private, TEST_VA, PGSIZE, RW_FLAGS);
    struct Page *source = map_page(parent, TEST_VA, RW_PTE, 0x7b);
    assert(dup_mmap(child, parent) == 0);
    pte_t before = entry(parent, TEST_VA);
    assert(copy_range(private->pgdir, parent->pgdir, TEST_VA,
                      TEST_VA + PGSIZE, false) == 0);
    assert(entry(parent, TEST_VA) == before && page_ref(source) == 2);
    assert((entry(private, TEST_VA) & (PTE_W | PTE_COW)) == PTE_W);
    assert(get_page(private->pgdir, TEST_VA, NULL) != source);
    assert(memcmp(data_at(private, TEST_VA), data_at(parent, TEST_VA), PGSIZE) == 0);
    *data_at(private, TEST_VA) = 0x8c;
    assert(*data_at(parent, TEST_VA) == 0x7b && *data_at(child, TEST_VA) == 0x7b);
    destroy_mm(parent);
    destroy_mm(child);
    destroy_mm(private);
    clean_case("private copy of an existing COW page restores only its own write bit");
}

/* LAB5 CHALLENGE 2510718 李东: execute the real C trap dispatcher. */
static bool dispatch(struct mm_struct *mm, struct trapframe *tf)
{
    static struct proc_struct process;
    process.mm = mm;
    current = &process;
    trap_exit_code = 0;
    exit_count = exception_count = interrupt_count = 0;
    dispatch_armed = true;
    if (setjmp(dispatch_exit) == 0)
    {
        trap_dispatch(tf);
        dispatch_armed = false;
        current = NULL;
        return false;
    }
    dispatch_armed = false;
    current = NULL;
    return true;
}

static struct trapframe store_fault(uintptr_t address, bool kernel)
{
    struct trapframe tf = {0};
    tf.cause = CAUSE_STORE_PAGE_FAULT;
    tf.status = kernel ? SSTATUS_SPP : 0;
    tf.epc = 0x12345678;
    tf.tval = address;
    return tf;
}

static void test_trap_cow_success(void)
{
    for (int kernel = 0; kernel < 2; ++kernel)
    {
        struct mm_struct *parent = new_mm(), *child = new_mm();
        add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
        struct Page *source = map_page(parent, TEST_VA, RW_PTE, 0x61);
        assert(dup_mmap(child, parent) == 0);
        struct trapframe tf = store_fault(TEST_VA + 3, kernel);
        assert(!dispatch(child, &tf));
        assert(tf.epc == 0x12345678 && tf.tval == TEST_VA + 3);
        assert(exit_count == 0 && exception_count == 0 && interrupt_count == 0);
        assert((entry(child, TEST_VA) & (PTE_W | PTE_COW)) == PTE_W);
        assert(get_page(child->pgdir, TEST_VA, NULL) != source && page_ref(source) == 1);
        assert(memcmp(data_at(child, TEST_VA), data_at(parent, TEST_VA), PGSIZE) == 0);
        destroy_mm(child);
        destroy_mm(parent);
    }
    clean_case("user and kernel COW stores dispatch successfully without advancing epc");
}

static void test_trap_readonly_and_oom(void)
{
    for (int kernel = 0; kernel < 2; ++kernel)
    {
        struct mm_struct *parent = new_mm(), *child = new_mm();
        add_region(parent, TEST_VA, PGSIZE, RW_FLAGS);
        add_region(parent, TEST_VA + PGSIZE, PGSIZE, VM_READ);
        struct Page *source = map_page(parent, TEST_VA, RW_PTE, 0x72);
        map_page(parent, TEST_VA + PGSIZE, PTE_U | PTE_R, 0x83);
        assert(dup_mmap(child, parent) == 0);
        struct trapframe tf = store_fault(TEST_VA + PGSIZE, kernel);
        pte_t ro_before = entry(child, TEST_VA + PGSIZE);
        assert(dispatch(child, &tf));
        assert(exit_count == 1 && trap_exit_code == -E_INVAL && exception_count == 0);
        assert(tf.epc == 0x12345678 && entry(child, TEST_VA + PGSIZE) == ro_before);

        tf = store_fault(TEST_VA, kernel);
        pte_t cow_before = entry(child, TEST_VA);
        page_budget = 0;
        assert(dispatch(child, &tf));
        page_budget = -1;
        assert(exit_count == 1 && trap_exit_code == -E_NO_MEM && exception_count == 0);
        assert(tf.epc == 0x12345678 && entry(child, TEST_VA) == cow_before);
        assert(page_ref(source) == 2 && *data_at(child, TEST_VA) == 0x72);
        destroy_mm(child);
        destroy_mm(parent);
    }
    clean_case("read-only and OOM faults request process exit, preserving mappings");
}

static void test_trap_fallback_and_bounds(void)
{
    struct mm_struct *mm = new_mm();
    add_region(mm, TEST_VA, PGSIZE, RW_FLAGS);
    map_page(mm, TEST_VA, RW_PTE, 0x94);
    const uintptr_t missing[] = {TEST_VA + PGSIZE, TEST_VA + PTSIZE};
    for (size_t i = 0; i < sizeof(missing) / sizeof(missing[0]); ++i)
    {
        struct trapframe tf = store_fault(missing[i], false);
        assert(!dispatch(mm, &tf));
        assert(exit_count == 0 && exception_count == 1 && tf.epc == 0x12345678);
    }
    const uintptr_t invalid[] = {USERBASE - 1, USERTOP, UINTPTR_MAX};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
    {
        assert(do_cow_fault(mm, invalid[i]) == -E_INVAL);
        struct trapframe tf = store_fault(invalid[i], false);
        assert(dispatch(mm, &tf));
        assert(exit_count == 1 && trap_exit_code == -E_INVAL && exception_count == 0);
        assert(tf.epc == 0x12345678);
    }
    struct trapframe kernel = store_fault(KERNBASE, true);
    assert(!dispatch(mm, &kernel));
    assert(exit_count == 0 && exception_count == 1);
    destroy_mm(mm);
    clean_case("unmapped/kernel faults retain fallback; user address overflow is rejected");
}

int main(void)
{
    setbuf(stdout, NULL);
    test_fork_isolation();
    test_readonly();
    test_generations_and_exit();
    test_oom();
    test_copyout();
    test_failed_fork_cleanup();
    test_failed_vma_allocation();
    test_partial_exit_range();
    test_eager_copy();
    test_eager_copy_of_cow();
    test_trap_cow_success();
    test_trap_readonly_and_oom();
    test_trap_fallback_and_bounds();
    puts("All COW host regressions passed (actual kernel functions and C dispatch; hardware traps not emulated).");
    return 0;
}
