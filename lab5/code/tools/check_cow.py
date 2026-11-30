#!/usr/bin/env python3
"""LAB5 CHALLENGE 2510718 李东

Run COW regressions against functions extracted from the actual kernel sources.
Usage (Linux/WSL): python3 tools/check_cow.py [--cc gcc]

The host shim substitutes physical memory, interrupts and TLB operations only.
It does not emulate RISC-V traps or replace the COW implementation. Full kernel
integration still needs the other lab modules and a QEMU run.
"""

import argparse
from pathlib import Path
import re
import subprocess
import tempfile


def closing_brace(text, opening):
    """Find the matching brace, ignoring C comments and quoted strings."""
    depth = 0
    token = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|'
                       r"'(?:\\.|[^'\\])*'|[{}]", re.S)
    for match in token.finditer(text, opening):
        if match.group() == "{":
            depth += 1
        elif match.group() == "}":
            depth -= 1
            if depth == 0:
                return match.end()
    raise ValueError("unbalanced C braces")


def function(path, name):
    text = path.read_text(encoding="utf-8-sig")
    pattern = (r"(?m)^[ \t]*(?:(?:static|inline)\s+)*"
               r"(?:struct\s+\w+|\w+)[ \t\r\n]*\**[ \t\r\n]*"
               + re.escape(name) + r"\s*\([^;{}]*\)\s*\{")
    match = re.search(pattern, text)
    if not match:
        raise ValueError(f"function {name} missing from {path}")
    opening = match.end() - 1
    code = text[match.start():closing_brace(text, opening)]
    prototype = text[match.start():opening].strip() + ";\n"
    line = text.count("\n", 0, match.start()) + 1
    return prototype, f'#line {line} "{path.as_posix()}"\n{code}\n'


def structure(path, name):
    text = path.read_text(encoding="utf-8-sig")
    match = re.search(r"\bstruct\s+" + re.escape(name) + r"\s*\{", text)
    if not match:
        raise ValueError(f"struct {name} missing from {path}")
    return text[match.start():closing_brace(text, match.end() - 1)] + ";\n"


def defines(path, names):
    text = path.read_text(encoding="utf-8-sig")
    result = []
    for name in names:
        match = re.search(r"(?m)^#define\s+" + re.escape(name)
                          + r"\b(?:[^\n]*\\\n)*[^\n]*", text)
        if not match:
            raise ValueError(f"macro {name} missing from {path}")
        result.append(match.group())
    return "\n".join(result) + "\n"


def build_source(root):
    mm = root / "kern/mm"
    sources = [
        (mm / "pmm.h", ["page_ref", "set_page_ref", "page_ref_inc",
                         "page_ref_dec", "pte_create"]),
        (mm / "vmm.h", ["mm_count", "set_mm_count", "mm_count_inc",
                         "mm_count_dec"]),
        (mm / "pmm.c", ["get_pte", "get_page", "page_remove_pte",
                         "page_insert", "page_remove", "unmap_range",
                         "exit_range", "copy_range"]),
        (mm / "vmm.c", ["mm_create", "vma_create", "find_vma",
                         "check_vma_overlap", "insert_vma_struct", "mm_destroy",
                         "mm_map", "user_mem_check", "dup_mmap", "exit_mmap",
                         "do_cow_fault", "copy_to_user"]),
        (root / "kern/trap/trap.c", ["trap_in_kernel", "trap_dispatch"]),
    ]
    extracted = [function(path, name) for path, names in sources for name in names]
    header = "\n".join([
        '#include "check_cow_shim.h"',
        (root / "libs/list.h").read_text(encoding="utf-8-sig")
            .replace("#include <defs.h>", ""),
        (mm / "mmu.h").read_text(encoding="utf-8-sig")
            .replace("#include <defs.h>", ""),
        (root / "libs/error.h").read_text(encoding="utf-8-sig"),
        defines(mm / "memlayout.h", ["KERNBASE", "KMEMSIZE", "KERNTOP",
                                      "USERBASE", "USERTOP", "USER_ACCESS",
                                      "KERN_ACCESS"]),
        defines(mm / "vmm.h", ["VM_READ", "VM_WRITE", "VM_EXEC", "VM_STACK",
                                "le2vma"]),
        defines(root / "libs/riscv.h", ["PTE_TABLE", "SSTATUS_SPP",
                                       "CAUSE_STORE_PAGE_FAULT"]),
        "typedef uintptr_t pte_t, pde_t;\ntypedef bool lock_t;\n",
        structure(mm / "memlayout.h", "Page"),
        "struct mm_struct;\n",
        structure(mm / "vmm.h", "vma_struct"),
        structure(mm / "vmm.h", "mm_struct"),
        structure(root / "kern/trap/trap.h", "pushregs"),
        structure(root / "kern/trap/trap.h", "trapframe"),
        '#include "check_cow_memory.h"',
    ])
    return (header + "\n" + "".join(p for p, _ in extracted) + "\n"
            + "\n".join(body for _, body in extracted)
            + '\n#include "check_cow_cases.c"\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="gcc", help="host C compiler")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    try:
        source = build_source(root)
        with tempfile.TemporaryDirectory(prefix="lab5-cow-check-") as folder:
            work = Path(folder)
            generated = work / "cow_actual.c"
            generated.write_text(source, encoding="utf-8")
            executable = work / "cow_check"
            subprocess.run([args.cc, "-std=gnu99", "-O1", "-g", "-Wall",
                            "-Wextra", "-Werror", "-Wno-unused-function",
                            "-Wno-unused-parameter", "-fsanitize=undefined",
                            "-fno-sanitize-recover=all", "-I", str(root / "tools"),
                            str(generated), "-o", str(executable)], check=True)
            subprocess.run([str(executable)], check=True)
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"COW check failed: {error}\n")


if __name__ == "__main__":
    main()
