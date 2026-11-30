#include <ulib.h>
#include <stdio.h>
#include <error.h>

static volatile unsigned char zeros[8200];
static volatile int value = 17;

int main(void)
{
    assert(getpid() == 2 && value == 17);
    for (size_t i = 0; i < sizeof(zeros); i++)
        assert(zeros[i] == 0);
    cprintf("load: pid=2 data=17 bss=8200 zero bytes\n");

    int first = fork();
    assert(first >= 0);
    if (first == 0) {
        value = 41;
        zeros[8192] = 1;
        assert(getpid() != 2);
        exit(value);
    }
    int second = fork();
    assert(second >= 0);
    if (second == 0) {
        assert(value == 17 && zeros[8192] == 0);
        exit(52);
    }
    assert(first != second);
    int status;
    assert(waitpid(second, &status) == 0 && status == 52);
    assert(waitpid(first, &status) == 0 && status == 41);
    assert(waitpid(first, &status) == -E_BAD_PROC);
    assert(wait() == -E_BAD_PROC);
    assert(value == 17 && zeros[8192] == 0);
    cprintf("fork/wait: statuses=52,41 parent=17 repeated wait rejected\n");
    cprintf("proclife pass.\n");
    return 0;
}
