// LAB5 CHALLENGE 2510718 李东
#include <ulib.h>
#include <stdio.h>
#include <error.h>

#define PAGE_SIZE 4096

// Keep the data, kernel output buffer and read-only object on separate pages.
static volatile unsigned char data[2 * PAGE_SIZE]
    __attribute__((aligned(PAGE_SIZE)));
static int status_page[PAGE_SIZE / sizeof(int)]
    __attribute__((aligned(PAGE_SIZE)));
static const unsigned char readonly_page[PAGE_SIZE]
    __attribute__((aligned(PAGE_SIZE))) = {0x5a};

// LAB5 CHALLENGE 2510718 李东
static void
fill_pattern(unsigned char seed)
{
    for (int i = 0; i < sizeof(data); i++)
    {
        data[i] = (unsigned char)(seed + i % 251);
    }
}

// LAB5 CHALLENGE 2510718 李东
static void
check_pattern(unsigned char seed)
{
    // Check every byte, including both sides of the page boundary.
    for (int i = 0; i < sizeof(data); i++)
    {
        assert(data[i] == (unsigned char)(seed + i % 251));
    }
}

// LAB5 CHALLENGE 2510718 李东
static void
wait_code(int pid, int expected)
{
    int code = 0;
    assert(pid > 0);
    assert(waitpid(pid, &code) == 0);
    assert(code == expected);
}

// LAB5 CHALLENGE 2510718 李东
static void
test_isolation(int wait_first)
{
    fill_pattern(0x10);
    int pid = fork();
    assert(pid >= 0);
    if (pid == 0)
    {
        // Vary the interleaving without requiring either process to run first.
        if (!wait_first)
        {
            yield();
        }
        check_pattern(0x10);
        fill_pattern(0x20);
        yield();
        check_pattern(0x20);
        exit(21);
    }

    if (wait_first)
    {
        // The child writes and exits before the parent's first write.
        wait_code(pid, 21);
        check_pattern(0x10);
        fill_pattern(0x40);
    }
    else
    {
        // The parent writes immediately; the child must retain its snapshot.
        fill_pattern(0x40);
        yield();
        check_pattern(0x40);
        wait_code(pid, 21);
    }
    check_pattern(0x40);
}

// LAB5 CHALLENGE 2510718 李东
static void
test_generations(void)
{
    fill_pattern(0x30);
    int pid = fork();
    assert(pid >= 0);
    if (pid == 0)
    {
        // Fork again while these pages are still COW in the child.
        int grandchild = fork();
        assert(grandchild >= 0);
        if (grandchild == 0)
        {
            check_pattern(0x30);
            fill_pattern(0x32);
            yield();
            check_pattern(0x32);
            exit(32);
        }
        check_pattern(0x30);
        fill_pattern(0x31);
        wait_code(grandchild, 32);
        check_pattern(0x31);
        exit(31);
    }
    fill_pattern(0x33);
    wait_code(pid, 31);
    check_pattern(0x33);
}

// LAB5 CHALLENGE 2510718 李东
static void
test_wait_store(void)
{
    status_page[0] = -1;
    status_page[PAGE_SIZE / sizeof(int) - 1] = 0x7654;
    int pid = fork();
    assert(pid >= 0);
    if (pid == 0)
    {
        assert(status_page[0] == -1);
        exit(73);
    }
    // Do not write this page after fork: waitpid must handle its COW mapping.
    assert(waitpid(pid, &status_page[0]) == 0);
    assert(status_page[0] == 73);
    assert(status_page[PAGE_SIZE / sizeof(int) - 1] == 0x7654);
}

// LAB5 CHALLENGE 2510718 李东
static void
test_readonly(void)
{
    int pid = fork();
    assert(pid >= 0);
    if (pid == 0)
    {
        // Volatile forces a real store to the const object's read-only page.
        volatile unsigned char *p =
            (volatile unsigned char *)(uintptr_t)readonly_page;
        p[PAGE_SIZE / 2] = 0xa5;
        exit(99);
    }
    // The COW handler rejects a genuinely read-only VMA with -E_INVAL.
    wait_code(pid, -E_INVAL);
    const volatile unsigned char *p = readonly_page;
    assert(p[0] == 0x5a && p[PAGE_SIZE / 2] == 0);
}

// LAB5 CHALLENGE 2510718 李东
int
main(void)
{
    test_isolation(0);
    test_isolation(1);
    test_generations();
    test_wait_store();
    test_readonly();
    cprintf("cowtest pass.\n");
    return 0;
}
