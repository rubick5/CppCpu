#!/bin/sh
# Builds one C file into raw RV32I machine code that is loaded at address 0:
#   build_program.sh <llvm bin dir> <in.c> <out.bin>
# The C file needs a main(). setup/start.s calls it, and setup/link.ld decides
# where everything goes in memory.
# There's no C library, and * / % usually need one on rv32i: the linker then
# says "undefined symbol: __mulsi3" or similar.
set -eu
llvm=$1
src=$2
bin=$3
out=${bin%.bin}
setup=$(dirname "$0")/../setup

# Homebrew installs the linker separately, next to llvm (brew install lld).
lld=${llvm%/llvm/bin}/lld/bin/ld.lld
if [ ! -x "$lld" ]; then
    echo "error: no linker at $lld (brew install lld)" >&2
    exit 1
fi

target="--target=riscv32 -march=rv32i -mabi=ilp32"

# 1. Compile and assemble: each source file becomes a .o with no addresses yet.
# $target is unquoted so that it splits into separate flags.
"$llvm/clang" $target -ffreestanding -fno-asynchronous-unwind-tables \
    -O1 -Wall -Wextra -c "$src" -o "$out.o"
"$llvm/clang" $target -c "$setup/start.s" -o "$out.start.o"

# 2. Link: link.ld gives everything an address, and calls and globals get
# filled in. --no-relax keeps the instructions as the compiler wrote them.
"$lld" -m elf32lriscv --no-relax -T "$setup/link.ld" \
    "$out.start.o" "$out.o" -o "$out.elf"

# 3. Check: the cpu starts at address 0, whatever ENTRY in link.ld says.
if ! "$llvm/llvm-nm" "$out.elf" | grep -q '^00000000 T _start$'; then
    echo "error: _start isn't at address 0: check .text.start in link.ld" >&2
    exit 1
fi

# 4. Strip the ELF wrapping, leaving just the bytes to copy into memory.
"$llvm/llvm-objcopy" -O binary "$out.elf" "$bin"
