#!/bin/sh
# Compiles one C file to raw RV32I machine code that is loaded at address 0:
#   build_program.sh <llvm bin dir> <in.c> <out.bin>
# There's no link step yet, so this stops if the program would need one.
set -eu
llvm=$1
src=$2
bin=$3
obj=${bin%.bin}.o

# -mno-relax makes the assembler fill in branch offsets itself instead of
# leaving them to the linker.
"$llvm/clang" --target=riscv32 -march=rv32i -mabi=ilp32 -mno-relax \
    -nostdlib -ffreestanding -fno-asynchronous-unwind-tables -O1 -Wall -Wextra -c "$src" -o "$obj"

relocs=$("$llvm/llvm-objdump" -r "$obj" | grep R_RISCV || true)
if [ -n "$relocs" ]; then
    echo "error: $src needs a linker, which isn't set up yet. It refers to:" >&2
    echo "$relocs" | awk '{print "  " $3}' | sort -u >&2
    echo "(calls, globals, and * / % on rv32i all do this)" >&2
    exit 1
fi

if ! "$llvm/llvm-nm" "$obj" | grep -q '^00000000 T _start$'; then
    echo "error: $src must have _start as its first function: the cpu starts at address 0" >&2
    exit 1
fi

"$llvm/llvm-objcopy" -O binary --only-section=.text "$obj" "$bin"
