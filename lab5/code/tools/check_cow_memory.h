/* LAB5 CHALLENGE 2510718 李东
 * Simulated physical RAM and fault-injectable allocators for host tests.
 * No page-table or COW algorithm is implemented here.
 */
#define TEST_PAGES 256
static struct Page page_pool[TEST_PAGES];
static unsigned char ram[(TEST_PAGES + 1) * PGSIZE] __attribute__((aligned(PGSIZE)));
static bool allocated[TEST_PAGES];
static int page_budget = -1;
static int heap_budget = -1;
static size_t live_pages, live_heap, alloc_calls, tlb_flushes;

static struct Page *alloc_pages(size_t count)
{
    assert(count == 1);
    if (page_budget == 0)
        return NULL;
    if (page_budget > 0)
        --page_budget;
    for (size_t i = 0; i < TEST_PAGES; ++i)
    {
        if (!allocated[i])
        {
            allocated[i] = true;
            memset(&page_pool[i], 0, sizeof(page_pool[i]));
            memset(ram + (i + 1) * PGSIZE, 0xcc, PGSIZE);
            ++live_pages;
            ++alloc_calls;
            return &page_pool[i];
        }
    }
    return NULL;
}

static void free_pages(struct Page *page, size_t count)
{
    ptrdiff_t i = page - page_pool;
    assert(count == 1 && i >= 0 && i < TEST_PAGES && allocated[i]);
    allocated[i] = false;
    memset(ram + (i + 1) * PGSIZE, 0xdd, PGSIZE);
    --live_pages;
}

#define alloc_page() alloc_pages(1)
#define free_page(page) free_pages(page, 1)

static uintptr_t page2ppn(struct Page *page)
{
    ptrdiff_t i = page - page_pool;
    assert(i >= 0 && i < TEST_PAGES && allocated[i]);
    return (uintptr_t)i + 1;
}

static uintptr_t page2pa(struct Page *page) { return page2ppn(page) * PGSIZE; }

static void *host_kaddr(uintptr_t pa)
{
    size_t i = pa / PGSIZE;
    assert(i > 0 && i <= TEST_PAGES && allocated[i - 1]);
    return ram + pa;
}

#define KADDR(pa) host_kaddr(pa)

static void *page2kva(struct Page *page) { return KADDR(page2pa(page)); }

static struct Page *pa2page(uintptr_t pa)
{
    size_t i = pa / PGSIZE;
    assert(i > 0 && i <= TEST_PAGES && allocated[i - 1]);
    return &page_pool[i - 1];
}

static struct Page *pte2page(pte_t pte)
{
    assert(pte & PTE_V);
    return pa2page(PTE_ADDR(pte));
}

static struct Page *pde2page(pde_t pde) { return pte2page(pde); }

static struct Page *kva2page(void *ptr)
{
    uintptr_t offset = (unsigned char *)ptr - ram;
    return pa2page(offset);
}

static void *kmalloc(size_t size)
{
    if (heap_budget == 0)
        return NULL;
    if (heap_budget > 0)
        --heap_budget;
    void *ptr = malloc(size);
    assert(ptr != NULL);
    ++live_heap;
    return ptr;
}

static void kfree(void *ptr)
{
    assert(ptr != NULL && live_heap > 0);
    --live_heap;
    free(ptr);
}

static void lock_init(lock_t *lock) { *lock = false; }
static void tlb_invalidate(pde_t *pgdir, uintptr_t va) { ++tlb_flushes; }
static void flush_tlb(void) { ++tlb_flushes; }

/* LAB5 CHALLENGE 2510718 李东: observe dispatch outcomes without a scheduler. */
struct proc_struct { struct mm_struct *mm; };
static struct proc_struct *current;
static jmp_buf dispatch_exit;
static bool dispatch_armed;
static int trap_exit_code;
static unsigned int exit_count, exception_count, interrupt_count;

static int do_exit(int error_code)
{
    assert(dispatch_armed);
    trap_exit_code = error_code;
    ++exit_count;
    longjmp(dispatch_exit, 1);
}

static void exception_handler(struct trapframe *tf) { ++exception_count; }
static void interrupt_handler(struct trapframe *tf) { ++interrupt_count; }
