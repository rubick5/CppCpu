// Whole-CPU tests for lui and auipc: put a program in memory, call Cpu::Run()
// until it exits, then check the registers and memory. See cpu_test_harness.h
// for how programs are set up and ended.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'lui x5, 0x12345' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// (it prints the bytes little-endian; the constants here are the 32-bit words).

#include <cstdint>
#include <string>
#include <utility>
#include "cpu_test_harness.h"

using namespace sim;
using namespace cpu_test;

namespace {
    constexpr std::uint32_t kNop    = 0x00000013;   // addi x0, x0, 0
    constexpr std::uint32_t kLoadX5 = 0x10002283;   // lw x5, 0x100(x0)

    void lui_values() {
        auto mem = with_program({
            0x123452B7,   // lui x5, 0x12345
            0x00000337,   // lui x6, 0
            0x7FFFF3B7,   // lui x7, 0x7FFFF
            0x80000437,   // lui x8, 0x80000
            0xFFFFF4B7,   // lui x9, 0xFFFFF
            0x00001FB7,   // lui x31, 1
            0x12345037,   // lui x0, 0x12345
        });
        Cpu cpu(std::move(mem));
        run_without_stores("lui_values", cpu);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t want = 0;
            if (r == 5) want = 0x12345000;
            if (r == 7) want = 0x7FFFF000;
            if (r == 8) want = 0x80000000;
            if (r == 9) want = 0xFFFFF000;
            if (r == 31) want = 0x00001000;
            if (r == kA7) want = kSyscallExit;   // set by the exit sequence
            check_reg("lui_values", cpu, r, want);
        }
    }

    // lui replaces the whole register: the low 12 bits become zero.
    void lui_clears_low_bits() {
        auto mem = with_program({
            kLoadX5,      // x5 = 0xFFFFFFFF
            0x123452B7,   // lui x5, 0x12345
        });
        mem->Write(0x100, 0xFFFFFFFF, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run_without_stores("lui_clears_low_bits", cpu);

        check_reg("lui over 0xffffffff", cpu, 5, 0x12345000);
    }

    // How "li" builds any 32-bit constant. addi sign-extends its immediate, so
    // when that's negative the lui part is one higher (0xDEADC, not 0xDEADB).
    void lui_addi_constants() {
        auto mem = with_program({
            0x123452B7,   // lui  x5, 0x12345
            0x67828293,   // addi x5, x5, 0x678
            0xDEADC337,   // lui  x6, 0xDEADC
            0xEEF30313,   // addi x6, x6, -273
        });
        Cpu cpu(std::move(mem));
        run_without_stores("lui_addi_constants", cpu);

        check_reg("li x5, 0x12345678", cpu, 5, 0x12345678);
        check_reg("li x6, 0xDEADBEEF", cpu, 6, 0xDEADBEEF);
    }

    // Sets up sp near the top of memory, as a real program's start code does,
    // then uses the stack.
    void lui_stack_pointer() {
        auto mem = with_program({
            kLoadX5,      // x5 = 0x89ABCDEF
            0x00001137,   // lui  sp, 1
            0xFF010113,   // addi sp, sp, -16
            0x00512623,   // sw   x5, 12(sp)
            0x00C12303,   // lw   x6, 12(sp)
        });
        mem->Write(0x100, 0x89ABCDEF, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run_with_stores("lui_stack_pointer", cpu, {{0xFFC, 0xEF}, {0xFFD, 0xCD}, {0xFFE, 0xAB}, {0xFFF, 0x89}});

        check_reg("sp", cpu, 2, 0xFF0);
        check_reg("value back from the stack", cpu, 6, 0x89ABCDEF);
    }

    // auipc adds the address of the auipc itself, so each one here differs.
    void auipc_values() {
        auto mem = with_program({
            0x00000297,   // 0x00  auipc x5, 0
            0x00000317,   // 0x04  auipc x6, 0
            0x00001397,   // 0x08  auipc x7, 1
            0xFFFFF417,   // 0x0C  auipc x8, 0xFFFFF    -0x1000
            0x80000497,   // 0x10  auipc x9, 0x80000
            0x12345017,   // 0x14  auipc x0, 0x12345
        });
        Cpu cpu(std::move(mem));
        run_without_stores("auipc_values", cpu);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t want = 0;
            if (r == 6) want = 0x00000004;
            if (r == 7) want = 0x00001008;
            if (r == 8) want = 0xFFFFF00C;
            if (r == 9) want = 0x80000010;
            if (r == kA7) want = kSyscallExit;
            check_reg("auipc_values", cpu, r, want);
        }
    }

    // How compiled code reads a global: auipc + a load with the low offset.
    void auipc_load() {
        auto mem = with_program({
            kNop,         // 0x00
            0x00000297,   // 0x04  auipc x5, 0
            0x1F82A303,   // 0x08  lw    x6, 0x1F8(x5)   address 0x1FC
        });
        mem->Write(0x1FC, 0x12345678, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run_without_stores("auipc_load", cpu);

        check_reg("pc-relative load", cpu, 6, 0x12345678);
    }

    // How compiled code calls a function before the linker shortens it to jal.
    void auipc_jalr_call() {
        auto mem = with_program({
            0x00000097,   // 0x00  auipc ra, 0
            0x010080E7,   // 0x04  jalr  ra, 16(ra)      to 0x10
            0x0100006F,   // 0x08  jal   x0, 16          to 0x18, the exit
            0x00100413,   // 0x0C  addi  x8, x0, 1       never runs
            0x02A00513,   // 0x10  addi  a0, x0, 42      the function
            0x00008067,   // 0x14  jalr  x0, 0(ra)       ret
        });
        Cpu cpu(std::move(mem));
        run_without_stores("auipc_jalr_call", cpu);

        check_reg("return address", cpu, 1, 0x08);
        check_reg("skipped instruction", cpu, 8, 0);
        if (cpu.exit_code() != 42) {
            fail("auipc_jalr_call", "exit_code() = " + std::to_string(cpu.exit_code()) + ", want 42");
        }
    }
} // namespace

int main() {
    run_test("lui_values", lui_values);
    run_test("lui_clears_low_bits", lui_clears_low_bits);
    run_test("lui_addi_constants", lui_addi_constants);
    run_test("lui_stack_pointer", lui_stack_pointer);
    run_test("auipc_values", auipc_values);
    run_test("auipc_load", auipc_load);
    run_test("auipc_jalr_call", auipc_jalr_call);
    return finish("upper_imm_test");
}
