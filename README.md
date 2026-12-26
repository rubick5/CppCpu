# Cpp Cpu

This project is a RISC-V CPU simulator written in C++20. You write a program in
C, and the simulator runs its compiled machine code one instruction at a time.

The point of it is to provide a nice interface to plug in different kinds of
predictors (branch predictors, for example), then benchmark them on different
programs, which you can also write yourself. The predictor interface doesn't
exist yet: I'm getting the basic CPU right first.

## Status

Working now:

- In-order execution of the whole RV32I instruction set
- Compiling, linking and running C programs
- Tests for memory and for decoding and running each group of instructions
- Passing the official [riscv-tests](https://github.com/riscv-software-src/riscv-tests)
  for RV32I (`rv32ui`)

Planned:

- Counting instructions and cycles
- Pluggable branch predictors, and caches
- A pipeline and out-of-order execution

## Setup

You need:

- CMake 3.25 or newer
- A C++20 compiler
- LLVM with RISC-V support (`clang`, `llvm-objcopy`, `llvm-nm`) and its linker,
  `ld.lld`, to compile C programs for the simulator

Without LLVM and `ld.lld`, the simulator and its tests still build, but the
`run_*` targets below won't be there. If you have them and the build doesn't
find them, `CMakeLists.txt` shows how to point it at them.

Configure, build and run all the tests:

```sh
cmake --workflow --preset dev
```

## Running a program

```sh
cmake --build --preset dev --target run_fibonacci
```

This compiles `programs/fibonacci.c`, runs it on the simulator and prints
`exited with code 109`.

To run your own, add a file such as `programs/sum.c`:

```c
int main(void) {
    int total = 0;
    for (int i = 1; i <= 10; i++) {
        total += i;
    }
    return total;
}
```

It gets its own target automatically, so there's nothing to register:

```sh
cmake --build --preset dev --target run_sum
```

The value `main` returns is the exit code, which is the only output for now.
There are a few limits:

- Each program is a single `.c` file, with no C standard library.
- `*`, `/` and `%` usually fail to link (`undefined symbol: __mulsi3` or
  similar), because RV32I has no multiply or divide instructions.
- Code, globals and stack share 4 KB of memory. The size is set in both
  `src/memory/array_based_memory.h` and `setup/link.ld`, which have to match.

## Running the tests

After the first setup, rebuild and run the tests with:

```sh
cmake --build --preset dev && ctest --preset dev
```

Add `-R decode` to the `ctest` command to run only the tests whose names
contain "decode".

### Official RISC-V tests

These check each RV32I instruction, and need the same LLVM tools as running C
programs. They're off by default because turning them on downloads them:

```sh
cmake --preset dev -DRISCV_TESTS=ON
cmake --build --preset dev && ctest --preset dev -R rv32ui
```

They then stay on, and run with all the other tests. If one says
`exited with code 1007`, its case number 7 failed.

## Layout

| Folder | What's in it |
|---|---|
| `src/cpu` | The CPU loop and the instruction decoder |
| `src/instruction` | Instruction types and what each one does |
| `src/memory`, `src/register` | Memory and registers |
| `programs` | C programs to run, and the script that builds them |
| `setup` | Startup code (`start.s`) and memory layout (`link.ld`) for those programs, and startup code for the official tests |
| `tools` | `run_program`, which loads a built program and runs it |
| `test` | Tests: each `*_test.cpp` becomes its own test program |
