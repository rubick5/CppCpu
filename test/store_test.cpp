// Whole-CPU tests for stores (sb, sh, sw): put a program in memory, call
// Cpu::Run() until it exits, then check the registers and every byte of
// memory. See cpu_test_harness.h for how programs are set up and ended.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'sw x6, -4(x5)' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// (it prints the bytes little-endian; the constants here are the 32-bit words).

#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "cpu_test_harness.h"

using namespace sim;
using namespace cpu_test;

namespace {
    constexpr std::uint32_t kLoadX5 = 0x10002283;   // lw x5, 0x100(x0)
    constexpr std::uint32_t kLoadX6 = 0x10402303;   // lw x6, 0x104(x0)

    // Runs one store with x5 = base and x6 = value, and expects `bytes` at
    // `addr`. The memory around addr is filled with 0xAA first, so writing too
    // many bytes shows up even if the extra ones are zero. Also checks every
    // register, since stores don't write any.
    void check_store(const std::string& name, std::uint32_t store, std::uint32_t base, std::uint32_t value,
                     MemoryAddress addr, const std::vector<std::uint8_t>& bytes) {
        auto mem = with_program({kLoadX5, kLoadX6, store});
        mem->Write(0x100, base, AccessSize::Word);
        mem->Write(0x104, value, AccessSize::Word);
        for (MemoryAddress a = addr - 8; a < addr + 12 && a < kMemSize; ++a) {
            mem->Write(a, 0xAA, AccessSize::Byte);
        }

        std::vector<ByteAt> written;
        for (std::uint8_t byte : bytes) {
            written.push_back({static_cast<MemoryAddress>(addr + written.size()), byte});
        }
        Cpu cpu(std::move(mem));
        run_with_stores(name, cpu, written);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t want = 0;
            if (r == 5) want = base;
            if (r == 6) want = value;
            if (r == kA7) want = kSyscallExit;   // set by the exit sequence
            check_reg(name, cpu, r, want);
        }
    }

    constexpr std::uint32_t kValue = 0x89ABCDEF;   // four different bytes

    // Each width writes only the low bytes of rs2, lowest byte first.
    void each_width() {
        check_store("sb x6, 0(x5)", 0x00628023, 0x200, kValue, 0x200, {0xEF});
        check_store("sh x6, 0(x5)", 0x00629023, 0x200, kValue, 0x200, {0xEF, 0xCD});
        check_store("sw x6, 0(x5)", 0x0062A023, 0x200, kValue, 0x200, {0xEF, 0xCD, 0xAB, 0x89});
    }

    // Bytes and halves can go anywhere inside a word, not just at its start.
    void parts_of_a_word() {
        check_store("sb x6, 1(x5)", 0x006280A3, 0x200, kValue, 0x201, {0xEF});
        check_store("sb x6, 2(x5)", 0x00628123, 0x200, kValue, 0x202, {0xEF});
        check_store("sb x6, 3(x5)", 0x006281A3, 0x200, kValue, 0x203, {0xEF});
        check_store("sh x6, 2(x5)", 0x00629123, 0x200, kValue, 0x202, {0xEF, 0xCD});
    }

    void offsets() {
        const std::vector<std::uint8_t> word = {0xEF, 0xCD, 0xAB, 0x89};
        check_store("sw x6, 4(x5)",     0x0062A223, 0x200, kValue, 0x204, word);
        check_store("sw x6, -4(x5)",    0xFE62AE23, 0x200, kValue, 0x1FC, word);
        check_store("sw x6, 2047(x5)",  0x7E62AFA3, 0x201, kValue, 0xA00, word);
        check_store("sw x6, -2048(x5)", 0x8062A023, 0xA00, kValue, 0x200, word);
        // base + offset wraps around to 32 bits.
        check_store("sw x6, 2047(x5) with a wrapping address",
                                        0x7E62AFA3, 0xFFFFFA01, kValue, 0x200, word);
    }

    // The last places in memory where a word and a byte still fit.
    void end_of_memory() {
        check_store("sw to the last word", 0x0062A023, 0xFFC, kValue, 0xFFC, {0xEF, 0xCD, 0xAB, 0x89});
        check_store("sb to the last byte", 0x00628023, 0xFFF, kValue, 0xFFF, {0xEF});
    }

    // Storing x0 writes zeros, and one register can be both base and value.
    void register_edges() {
        check_store("sw x0, 0(x5)", 0x0002A023, 0x200, kValue, 0x200, {0x00, 0x00, 0x00, 0x00});
        check_store("sw x5, 0(x5)", 0x0052A023, 0x200, kValue, 0x200, {0x00, 0x02, 0x00, 0x00});
    }

    // Loads right after a store see what it wrote.
    void store_then_load() {
        auto mem = with_program({
            kLoadX5,      // x5 = 0x200
            kLoadX6,      // x6 = kValue
            0x0062A023,   // sw  x6, 0(x5)
            0x0002A383,   // lw  x7, 0(x5)
            0x00028403,   // lb  x8, 0(x5)
            0x0012C483,   // lbu x9, 1(x5)
            0x00229583,   // lh  x11, 2(x5)
        });
        mem->Write(0x100, 0x200, AccessSize::Word);
        mem->Write(0x104, kValue, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run_with_stores("store_then_load", cpu, {{0x200, 0xEF}, {0x201, 0xCD}, {0x202, 0xAB}, {0x203, 0x89}});

        check_reg("lw of the stored word", cpu, 7, kValue);
        check_reg("lb of its first byte", cpu, 8, 0xFFFFFFEF);
        check_reg("lbu of its second byte", cpu, 9, 0x000000CD);
        check_reg("lh of its upper half", cpu, 11, 0xFFFF89AB);
    }

    // Fills an array with 5, 4, 3, 2, 1, then reads it back and adds it up.
    void array_program() {
        auto mem = with_program({
            0x20000293,   // addi x5, x0, 0x200
            0x00500313,   // addi x6, x0, 5
            0x0062A023,   // sw   x6, 0(x5)       fill:
            0x00428293,   // addi x5, x5, 4
            0xFFF30313,   // addi x6, x6, -1
            0xFE031AE3,   // bne  x6, x0, -12     to fill
            0x20000293,   // addi x5, x0, 0x200
            0x00500313,   // addi x6, x0, 5
            0x0002A383,   // lw   x7, 0(x5)       sum:
            0x00750533,   // add  a0, a0, x7
            0x00428293,   // addi x5, x5, 4
            0xFFF30313,   // addi x6, x6, -1
            0xFE0318E3,   // bne  x6, x0, -16     to sum
        });
        Cpu cpu(std::move(mem));
        // The upper bytes of each word are zero, as they were before.
        run_with_stores("array_program", cpu, {{0x200, 5}, {0x204, 4}, {0x208, 3}, {0x20C, 2}, {0x210, 1}});

        if (cpu.exit_code() != 15) {
            fail("array_program", "exit_code() = " + std::to_string(cpu.exit_code()) + ", want 15");
        }
    }
} // namespace

int main() {
    run_test("each_width", each_width);
    run_test("parts_of_a_word", parts_of_a_word);
    run_test("offsets", offsets);
    run_test("end_of_memory", end_of_memory);
    run_test("register_edges", register_edges);
    run_test("store_then_load", store_then_load);
    run_test("array_program", array_program);
    return finish("store_test");
}
