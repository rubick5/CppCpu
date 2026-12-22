// Whole-CPU tests for jal and jalr: put a program in memory, call Cpu::Run()
// until it exits, then check the registers and memory. See cpu_test_harness.h
// for how programs are set up and ended.
//
// The tests see where the PC went by which instructions ran. A wrong jump can
// loop forever; the ctest timeout in CMakePresets.json catches that.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'jalr x1, 8(x5)' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// (it prints the bytes little-endian; the constants here are the 32-bit words).

#include <cstdint>
#include <exception>
#include <string>
#include <utility>
#include "cpu_test_harness.h"

using namespace sim;
using namespace cpu_test;

namespace {
    constexpr std::uint32_t kNop    = 0x00000013;   // addi x0, x0, 0
    constexpr std::uint32_t kLoadX5 = 0x10002283;   // lw x5, 0x100(x0)

    constexpr std::uint32_t kSetX7 = 0x00100393;    // addi x7, x0, 1
    constexpr std::uint32_t kSetX8 = 0x00100413;    // addi x8, x0, 1
    constexpr std::uint32_t kSetX9 = 0x00100493;    // addi x9, x0, 1

    // Runs this program, where `jump` should go to 0x10:
    //   0x00  first
    //   0x04  jump
    //   0x08  set x7      skipped
    //   0x0C  set x8      skipped
    //   0x10  set x9      the target
    // Then checks that x1 and x5 have the given values, x9 is set, and every
    // other register is untouched.
    void check_jump(const std::string& name, std::uint32_t first, std::uint32_t jump, std::uint32_t data_at_0x100,
                    std::uint32_t want_x1, std::uint32_t want_x5) {
        try {
            auto mem = with_program({first, jump, kSetX7, kSetX8, kSetX9});
            mem->Write(0x100, data_at_0x100, AccessSize::Word);
            Cpu cpu(std::move(mem));
            run_without_stores(name, cpu);

            for (RegIndex r = 0; r < kNumRegisters; ++r) {
                std::uint32_t want = 0;
                if (r == 1) want = want_x1;
                if (r == 5) want = want_x5;
                if (r == 9) want = 1;
                if (r == kA7) want = kSyscallExit;   // set by the exit sequence
                check_reg(name, cpu, r, want);
            }
        } catch (const std::exception& e) {
            // Caught here so one bad jump doesn't hide the other cases.
            fail(name, std::string("threw: ") + e.what());
        }
    }

    // The link is the address of the next instruction, 0x08.
    void jal_jumps_and_links() {
        check_jump("jal x1, 12", kNop, 0x00C000EF, 0, 8, 0);
        check_jump("jal x0, 12 (no link)", kNop, 0x00C0006F, 0, 0, 0);
    }

    void jal_backward() {
        auto mem = with_program({
            0x00C0006F,   // 0x00  jal x0, 12     to 0x0C
            kSetX9,       // 0x04
            0x0080006F,   // 0x08  jal x0, 8      to 0x10, the exit
            0xFF9FF0EF,   // 0x0C  jal x1, -8     to 0x04
        });
        Cpu cpu(std::move(mem));
        run_without_stores("jal_backward", cpu);

        check_reg("block reached by the backward jump ran", cpu, 9, 1);
        check_reg("link of the backward jump", cpu, 1, 0x10);
    }

    void jal_far() {
        auto mem = with_program({
            0x0010006F,   // 0x00  jal x0, 0x800  to 0x800
            kSetX8,       // 0x04  skipped
        });               // 0x08  the exit
        mem->Write(0x800, kSetX7, AccessSize::Word);
        mem->Write(0x804, 0x805FF06F, AccessSize::Word);   // jal x0, -0x7FC  to 0x08
        Cpu cpu(std::move(mem));
        run_without_stores("jal_far", cpu);

        check_reg("code at 0x800 ran", cpu, 7, 1);
        check_reg("code after the first jump was skipped", cpu, 8, 0);
    }

    // The target is x5 + offset, not relative to the PC.
    void jalr_jumps_and_links() {
        check_jump("jalr x1, 0(x5)",     kLoadX5, 0x000280E7, 0x10,       8, 0x10);
        check_jump("jalr x1, 8(x5)",     kLoadX5, 0x008280E7, 0x08,       8, 0x08);
        check_jump("jalr x1, -4(x5)",    kLoadX5, 0xFFC280E7, 0x14,       8, 0x14);
        check_jump("jalr x1, -2048(x5)", kLoadX5, 0x800280E7, 0x810,      8, 0x810);
        // 0xFFFFF811 + 2047 wraps around to 0x10.
        check_jump("jalr x1, 2047(x5) with a wrapping address",
                                         kLoadX5, 0x7FF280E7, 0xFFFFF811, 8, 0xFFFFF811);
        check_jump("jalr x0, 0(x5) (no link)", kLoadX5, 0x00028067, 0x10, 0, 0x10);
    }

    // The target uses x5's old value even though the link overwrites it.
    void jalr_same_register() {
        check_jump("jalr x5, 0(x5)", kLoadX5, 0x000282E7, 0x10, 0, 8);
    }

    // jalr clears bit 0 of the sum, after adding. In the odd + odd cases the
    // sum is already even, so clearing either part before adding goes wrong.
    void jalr_clears_lowest_bit() {
        check_jump("jalr x1, 0(x5) with x5 = 0x11",  kLoadX5, 0x000280E7, 0x11, 8, 0x11);
        check_jump("jalr x1, 1(x5) with x5 = 0x10",  kLoadX5, 0x001280E7, 0x10, 8, 0x10);
        check_jump("jalr x1, 1(x5) with x5 = 0x0f",  kLoadX5, 0x001280E7, 0x0F, 8, 0x0F);
        check_jump("jalr x1, -1(x5) with x5 = 0x11", kLoadX5, 0xFFF280E7, 0x11, 8, 0x11);
    }

    // Calls the same function from two places, so ret has to go back to a
    // different address each time.
    void call_and_return() {
        auto mem = with_program({
            0x00500513,   // 0x00  addi a0, x0, 5
            0x00C000EF,   // 0x04  jal  ra, 12       double()
            0x008000EF,   // 0x08  jal  ra, 8        double()
            0x00C0006F,   // 0x0C  jal  x0, 12       to the exit
            0x00A50533,   // 0x10  add  a0, a0, a0   double:
            0x00008067,   // 0x14  jalr x0, 0(ra)    ret
        });
        Cpu cpu(std::move(mem));
        run_without_stores("call_and_return", cpu);

        if (cpu.exit_code() != 20) {
            fail("call_and_return", "exit_code() = " + std::to_string(cpu.exit_code()) + ", want 20");
        }
    }

    // int sum(int n) { return n == 0 ? 0 : n + sum(n - 1); }
    // with a real stack frame for each call, as a compiler would do it.
    void recursion_with_stack() {
        auto mem = with_program({
            0x40000113,   // 0x00  addi sp, x0, 0x400
            0x00500513,   // 0x04  addi a0, x0, 5
            0x008000EF,   // 0x08  jal  ra, 8        sum(5)
            0x0340006F,   // 0x0C  jal  x0, 52       to the exit
            0x00051463,   // 0x10  bne  a0, x0, 8    sum:
            0x00008067,   // 0x14  jalr x0, 0(ra)    ret
            0xFF810113,   // 0x18  addi sp, sp, -8
            0x00112223,   // 0x1C  sw   ra, 4(sp)
            0x00A12023,   // 0x20  sw   a0, 0(sp)
            0xFFF50513,   // 0x24  addi a0, a0, -1
            0xFE9FF0EF,   // 0x28  jal  ra, -24      sum(n - 1)
            0x00012283,   // 0x2C  lw   x5, 0(sp)
            0x00412083,   // 0x30  lw   ra, 4(sp)
            0x00810113,   // 0x34  addi sp, sp, 8
            0x00550533,   // 0x38  add  a0, a0, x5
            0x00008067,   // 0x3C  jalr x0, 0(ra)    ret
        });
        Cpu cpu(std::move(mem));
        // Each frame holds n and the return address: 0x0C for the first call,
        // 0x2C for the recursive ones. Their upper bytes are zero, as before.
        run_with_stores("recursion_with_stack", cpu, {
            {0x3F8, 5}, {0x3FC, 0x0C},
            {0x3F0, 4}, {0x3F4, 0x2C},
            {0x3E8, 3}, {0x3EC, 0x2C},
            {0x3E0, 2}, {0x3E4, 0x2C},
            {0x3D8, 1}, {0x3DC, 0x2C},
        });

        check_reg("sp is back where it started", cpu, 2, 0x400);
        if (cpu.exit_code() != 15) {
            fail("recursion_with_stack", "exit_code() = " + std::to_string(cpu.exit_code()) + ", want 15");
        }
    }
} // namespace

int main() {
    run_test("jal_jumps_and_links", jal_jumps_and_links);
    run_test("jal_backward", jal_backward);
    run_test("jal_far", jal_far);
    run_test("jalr_jumps_and_links", jalr_jumps_and_links);
    run_test("jalr_same_register", jalr_same_register);
    run_test("jalr_clears_lowest_bit", jalr_clears_lowest_bit);
    run_test("call_and_return", call_and_return);
    run_test("recursion_with_stack", recursion_with_stack);
    return finish("jump_test");
}
