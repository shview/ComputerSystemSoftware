/* LAB5 CHALLENGE 2510718 李东
 * Host-only substrate; the tested COW/page-table functions come from kern/.
 */
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROUNDDOWN(a, n) ((a) - (a) % (n))
#define ROUNDUP(a, n) ROUNDDOWN((a) + (n) - 1, (n))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define to_struct(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))
#define panic(...) do { fprintf(stderr, __VA_ARGS__); abort(); } while (0)
#define cprintf printf

static bool irq_enabled = true;
#define local_intr_save(flag) do { (flag) = irq_enabled; irq_enabled = false; } while (0)
#define local_intr_restore(flag) do { irq_enabled = (flag); } while (0)
