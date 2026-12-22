// Whole-CPU tests for branches (beq, bne, blt, bge, bltu, bgeu): put a program
// in memory, call Cpu::Run() until it exits, then check the registers. See
// cpu_test_harness.h for how programs are set up and ended.
//
// Branches write no registers, so the tests see where the PC went by which
// instructions ran. A wrong branch can loop forever; the ctest timeout in
// CMakePresets.json catches that. The loop tests run last, so everything
// before them has already been reported if one hangs.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'beq x5, x6, 12' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// (it prints the bytes little-endian; the constants here are the 32-bit words).

#include <cstdint>
#include <string>
#include <utility>
#include "cpu_test_harness.h"

using namespace sim;
using namespace cpu_test;

namespace {
    constexpr std::uint32_t kLoadX5 = 0x10002283;   // lw x5, 0x100(x0)
    constexpr std::uint32_t kLoadX6 = 0x10402303;   // lw x6, 0x104(x0)

    constexpr std::uint32_t kSetX7 = 0x00100393;    // addi x7, x0, 1
    constexpr std::uint32_t kSetX8 = 0x00100413;    // addi x8, x0, 1
    constexpr std::uint32_t kSetX9 = 0x00100493;    // addi x9, x0, 1

    // All of these are "branch x5, x6, 12".
    constexpr std::uint32_t kBeq  = 0x00628663;
    constexpr std::uint32_t kBne  = 0x00629663;
    constexpr std::uint32_t kBlt  = 0x0062C663;
    constexpr std::uint32_t kBge  = 0x0062D663;
    constexpr std::uint32_t kBltu = 0x0062E663;
    constexpr std::uint32_t kBgeu = 0x0062F663;

    // Runs one branch with x5 = a and x6 = b:
    //   0x08  branch x5, x6, 12
    //   0x0C  set x7               skipped if taken
    //   0x10  set x8               skipped if taken
    //   0x14  set x9               the target: runs either way
    // Then checks every register, so a target that's off by an instruction
    // and a branch that writes a register both show up.
    void check_branch(const std::string& name, std::uint32_t branch_x5_x6_12,
                      std::uint32_t a, std::uint32_t b, bool taken) {
        const std::string label = name + (taken ? " (want taken)" : " (want not taken)");
        auto mem = with_program({kLoadX5, kLoadX6, branch_x5_x6_12, kSetX7, kSetX8, kSetX9});
        mem->Write(0x100, a, AccessSize::Word);
        mem->Write(0x104, b, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run_without_stores(label, cpu);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t want = 0;
            if (r == 5) want = a;
            if (r == 6) want = b;
            if (r == 7 || r == 8) want = taken ? 0 : 1;
            if (r == 9) want = 1;
            if (r == kA7) want = kSyscallExit;   // set by the exit sequence
            check_reg(label, cpu, r, want);
        }
    }

    constexpr std::uint32_t kMinus5 = 0xFFFFFFFB;
    constexpr std::uint32_t kIntMin = 0x80000000;
    constexpr std::uint32_t kIntMax = 0x7FFFFFFF;

    void equality() {
        check_branch("beq 5, 5",              kBeq, 5,       5,       true);
        check_branch("beq 5, 6",              kBeq, 5,       6,       false);
        check_branch("beq INT_MIN, 0",        kBeq, kIntMin, 0,       false);   // differ in the top bit only
        check_branch("bne 5, 5",              kBne, 5,       5,       false);
        check_branch("bne 5, 6",              kBne, 5,       6,       true);
        check_branch("bne INT_MIN, 0",        kBne, kIntMin, 0,       true);
    }

    // The mixed-sign pairs give opposite answers signed and unsigned.
    void signed_order() {
        check_branch("blt 3, 5",              kBlt, 3,       5,       true);
        check_branch("blt 5, 3",              kBlt, 5,       3,       false);
        check_branch("blt 5, 5",              kBlt, 5,       5,       false);
        check_branch("blt -5, 3",             kBlt, kMinus5, 3,       true);
        check_branch("blt 3, -5",             kBlt, 3,       kMinus5, false);
        check_branch("blt INT_MIN, INT_MAX",  kBlt, kIntMin, kIntMax, true);

        check_branch("bge 3, 5",              kBge, 3,       5,       false);
        check_branch("bge 5, 3",              kBge, 5,       3,       true);
        check_branch("bge 5, 5",              kBge, 5,       5,       true);
        check_branch("bge -5, 3",             kBge, kMinus5, 3,       false);
        check_branch("bge 3, -5",             kBge, 3,       kMinus5, true);
        check_branch("bge INT_MIN, INT_MAX",  kBge, kIntMin, kIntMax, false);
    }

    void unsigned_order() {
        check_branch("bltu 3, 5",                    kBltu, 3,       5,       true);
        check_branch("bltu 5, 3",                    kBltu, 5,       3,       false);
        check_branch("bltu 5, 5",                    kBltu, 5,       5,       false);
        check_branch("bltu 0xfffffffb, 3",           kBltu, kMinus5, 3,       false);
        check_branch("bltu 3, 0xfffffffb",           kBltu, 3,       kMinus5, true);
        check_branch("bltu 0x80000000, 0x7fffffff",  kBltu, kIntMin, kIntMax, false);

        check_branch("bgeu 3, 5",                    kBgeu, 3,       5,       false);
        check_branch("bgeu 5, 3",                    kBgeu, 5,       3,       true);
        check_branch("bgeu 5, 5",                    kBgeu, 5,       5,       true);
        check_branch("bgeu 0xfffffffb, 3",           kBgeu, kMinus5, 3,       true);
        check_branch("bgeu 3, 0xfffffffb",           kBgeu, 3,       kMinus5, false);
        check_branch("bgeu 0x80000000, 0x7fffffff",  kBgeu, kIntMin, kIntMax, true);
    }

    // Jumps over a block, back into it, then out again. Only reaches the exit
    // if the backward offset is added correctly.
    void backward_branch() {
        auto mem = with_program({
            0x00000663,   // 0x00  beq x0, x0, 12    to 0x0C
            kSetX9,       // 0x04
            0x00000463,   // 0x08  beq x0, x0, 8     to 0x10, the exit
            0xFE000CE3,   // 0x0C  beq x0, x0, -8    to 0x04
        });
        Cpu cpu(std::move(mem));
        run_without_stores("backward_branch", cpu);

        check_reg("block reached by the backward branch ran", cpu, 9, 1);
    }

    // Offsets that need the upper bits of the immediate, both ways.
    void far_branches() {
        auto mem = with_program({
            0x40000063,   // 0x00  beq x0, x0, 1024  to 0x400
            kSetX8,       // 0x04  skipped
        });               // 0x08  the exit
        mem->Write(0x400, kSetX7, AccessSize::Word);
        mem->Write(0x404, 0xC00002E3, AccessSize::Word);   // beq x0, x0, -1020  to 0x08
        Cpu cpu(std::move(mem));
        run_without_stores("far_branches", cpu);

        check_reg("code at 0x400 ran", cpu, 7, 1);
        check_reg("code after the first branch was skipped", cpu, 8, 0);
    }

    // for (x5 = 5; x5 != 0; --x5) a0 += 3;
    void countdown_loop() {
        auto mem = with_program({
            0x00500293,   // addi x5, x0, 5
            0x00350513,   // addi a0, a0, 3      loop:
            0xFFF28293,   // addi x5, x5, -1
            0xFE029CE3,   // bne  x5, x0, -8     to loop
        });
        Cpu cpu(std::move(mem));
        run_without_stores("countdown_loop", cpu);

        check_reg("5 * 3", cpu, 10, 15);
        check_reg("loop counter", cpu, 5, 0);
    }

    // 10 + 9 + ... + 1, with the answer as the exit code.
    void sum_loop_exit_code() {
        auto mem = with_program({
            0x00A00293,   // addi x5, x0, 10
            0x00550533,   // add  a0, a0, x5     loop:
            0xFFF28293,   // addi x5, x5, -1
            0xFE504CE3,   // blt  x0, x5, -8     to loop
        });
        Cpu cpu(std::move(mem));
        run_without_stores("sum_loop_exit_code", cpu);

        if (cpu.exit_code() != 55) {
            fail("sum_loop_exit_code", "exit_code() = " + std::to_string(cpu.exit_code()) + ", want 55");
        }
    }

    // 5 times round the outer loop, 3 times round the inner one.
    void nested_loops() {
        auto mem = with_program({
            0x00500293,   // addi x5, x0, 5
            0x00300313,   // addi x6, x0, 3
            0x00030393,   // addi x7, x6, 0      outer:
            0x00150513,   // addi a0, a0, 1      inner:
            0xFFF38393,   // addi x7, x7, -1
            0xFE039CE3,   // bne  x7, x0, -8     to inner
            0xFFF28293,   // addi x5, x5, -1
            0xFE0296E3,   // bne  x5, x0, -20    to outer
        });
        Cpu cpu(std::move(mem));
        run_without_stores("nested_loops", cpu);

        check_reg("5 * 3 iterations", cpu, 10, 15);
    }
} // namespace

int main() {
    run_test("equality", equality);
    run_test("signed_order", signed_order);
    run_test("unsigned_order", unsigned_order);
    run_test("backward_branch", backward_branch);
    run_test("far_branches", far_branches);
    run_test("countdown_loop", countdown_loop);
    run_test("sum_loop_exit_code", sum_loop_exit_code);
    run_test("nested_loops", nested_loops);
    return finish("branch_test");
}
