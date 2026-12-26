// Startup and exit code for the official riscv-tests (see CMakeLists.txt). The
// tests #include "riscv_test.h" and expect whoever runs them to supply it. The
// official one uses control registers this cpu doesn't have.
#pragma once

// These normally pick the instruction set and turn on extra cpu features.
#define RVTEST_RV64U
#define RVTEST_RV32U

// The tests keep the number of the current case in this register (x3).
#define TESTNUM gp

// Like start.s: link.ld puts .text.start first, at address 0. There's no stack,
// because these tests don't use one.
#define RVTEST_CODE_BEGIN \
    .section .text.start; \
    .globl _start;        \
_start:

// Never reached: every test ends in RVTEST_PASS or RVTEST_FAIL.
#define RVTEST_CODE_END unimp

// Exit code 0 means every case passed; 1000 + n means case n failed.
#define RVTEST_PASS \
    fence;          \
    li a7, 93;      \
    li a0, 0;       \
    ecall

#define RVTEST_FAIL         \
    fence;                  \
    li a7, 93;              \
    addi a0, TESTNUM, 1000; \
    ecall

// Labels around the test's data that some environments use.
#define RVTEST_DATA_BEGIN .align 4; .globl begin_signature; begin_signature:
#define RVTEST_DATA_END   .align 4; .globl end_signature;   end_signature:
