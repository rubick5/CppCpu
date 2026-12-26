// Whole-CPU tests for fence. This CPU runs one instruction at a time, so memory
// is always in order already and fence must do nothing except move on to the
// next instruction. See cpu_test_harness.h for how programs are set up and ended.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'fence rw, w' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// (it prints the bytes little-endian; the constants here are the 32-bit words).

#include <cstdint>
#include <string>
#include <utility>
#include "cpu_test_harness.h"

using namespace sim;
using namespace cpu_test;

namespace {
    constexpr std::uint32_t kFence     = 0x0FF0000F;   // fence (iorw, iorw)
    constexpr std::uint32_t kFenceRwW  = 0x0310000F;   // fence rw, w
    constexpr std::uint32_t kFenceTso  = 0x8330000F;   // fence.tso
    // fence with its unused rd and rs1 fields set to x5 and x6 (built by hand).
    // The spec says to ignore those fields, so x5 must not be written.
    constexpr std::uint32_t kFenceRdRs1 = 0x0FF3028F;

    // Every register and every byte of memory is the same after the fences.
    void fence_changes_nothing() {
        auto mem = with_program({kFence, kFenceRwW, kFenceTso, kFenceRdRs1});
        for (MemoryAddress addr = 0x100; addr < kMemSize; addr += 4) {
            mem->Write(addr, 0xA5000000 + addr, AccessSize::Word);
        }
        Cpu cpu(std::move(mem));
        for (RegIndex r = 1; r < kNumRegisters; ++r) {
            cpu.register_file().Write(r, 0xC0DE0000 + static_cast<std::uint32_t>(r));
        }
        run_without_stores("fence_changes_nothing", cpu);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t want = r == 0 ? 0 : 0xC0DE0000 + static_cast<std::uint32_t>(r);
            if (r == kA7) want = kSyscallExit;   // set by the exit sequence
            check_reg("fence_changes_nothing", cpu, r, want);
        }
    }

    // The instruction after a fence runs, exactly once.
    void fence_goes_to_next_instruction() {
        auto mem = with_program({
            0x00700293,   // addi x5, x0, 7
            kFence,
            0x00128293,   // addi x5, x5, 1
            kFence,
            kFence,
            0x00128293,   // addi x5, x5, 1
        });
        Cpu cpu(std::move(mem));
        run_without_stores("fence_goes_to_next_instruction", cpu);

        check_reg("fence_goes_to_next_instruction", cpu, 5, 9);
    }

    // What fence is for: a store before it is seen by a load after it.
    void fence_between_store_and_load() {
        auto mem = with_program({
            0x00700293,   // addi x5, x0, 7
            0x10502023,   // sw   x5, 0x100(x0)
            kFence,
            0x10002383,   // lw   x7, 0x100(x0)
        });
        Cpu cpu(std::move(mem));
        run_with_stores("fence_between_store_and_load", cpu, {{0x100, 7}});

        check_reg("fence_between_store_and_load", cpu, 7, 7);
    }

    void fence_in_loop() {
        auto mem = with_program({
            0x00300313,   //       addi x6, x0, 3
            0x00128293,   // loop: addi x5, x5, 1
            kFence,
            0xFFF30313,   //       addi x6, x6, -1
            0xFE031AE3,   //       bne  x6, x0, loop
        });
        Cpu cpu(std::move(mem));
        run_without_stores("fence_in_loop", cpu);

        check_reg("fence_in_loop", cpu, 5, 3);
        check_reg("fence_in_loop", cpu, 6, 0);
    }
} // namespace

int main() {
    run_test("fence_changes_nothing", fence_changes_nothing);
    run_test("fence_goes_to_next_instruction", fence_goes_to_next_instruction);
    run_test("fence_between_store_and_load", fence_between_store_and_load);
    run_test("fence_in_loop", fence_in_loop);
    return finish("fence_test");
}
