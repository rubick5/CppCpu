// Whole-CPU tests for loads: put a program and its data in memory, run
// Cpu::Cycle() once per instruction, then check the registers. Every run also
// checks that memory is byte-for-byte unchanged, since loads only read it.
//
// There's no ebreak/halt yet, so each test runs exactly as many cycles as it
// has instructions. Programs start at address 0 (the Cpu's starting PC); data
// lives at 0x100 and up, well clear of the code.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'lb x5, 0x100(x0)' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// (it prints the bytes little-endian; the constants here are the 32-bit words).
//
// Each check reports what's wrong and keeps going; main() returns non-zero if
// anything failed, which is what ctest looks at.

#include <cstdint>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "cpu/cpu.h"
#include "memory/array_based_memory.h"

using namespace sim;

namespace {
    // Must match the size of mem_arr_ in array_based_memory.h.
    constexpr MemoryAddress kMemSize = 4096;

    int failures = 0;

    std::string hex(std::uint32_t v) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "0x%08x", v);
        return buf;
    }

    std::string hex_byte(std::uint8_t v) {
        char buf[8];
        std::snprintf(buf, sizeof buf, "0x%02x", v);
        return buf;
    }

    void check_reg(const char* test, const Cpu& cpu, RegIndex reg, std::uint32_t want) {
        std::uint32_t got = cpu.register_file().Read(reg);
        if (got != want) {
            ++failures;
            std::cerr << "FAIL " << test << ": x" << reg << " = " << hex(got)
                      << ", want " << hex(want) << "\n";
        }
    }

    // Memory with the program's instruction words at 0, 4, 8, ...
    // The test adds its data with Write() before handing it to the Cpu.
    std::unique_ptr<ArrayBasedMemory> with_program(std::initializer_list<std::uint32_t> program) {
        auto mem = std::make_unique<ArrayBasedMemory>();
        MemoryAddress addr = 0;
        for (std::uint32_t word : program) {
            mem->Write(addr, word, AccessSize::Word);
            addr += 4;
        }
        return mem;
    }

    // Runs the given number of cycles. Loads only read memory, so every test
    // also checks that all of memory (program and data) is exactly as it was
    // before the run.
    void run(const char* test, Cpu& cpu, int cycles) {
        std::vector<std::uint8_t> before = cpu.memory().ReadRange(0, kMemSize);
        for (int i = 0; i < cycles; ++i) {
            cpu.Cycle();
        }
        std::vector<std::uint8_t> after = cpu.memory().ReadRange(0, kMemSize);

        for (MemoryAddress addr = 0; addr < kMemSize; ++addr) {
            if (after[addr] != before[addr]) {
                ++failures;
                std::cerr << "FAIL " << test << ": memory changed, first at " << hex(addr)
                          << ": " << hex_byte(before[addr]) << " -> " << hex_byte(after[addr]) << "\n";
                return;
            }
        }
    }

    // lb sign-extends bit 7, lbu fills with zeros, and a byte below 0x80
    // comes back unchanged either way.
    void byte_loads() {
        auto mem = with_program({
            0x10000283,   // lb  x5, 0x100(x0)
            0x10004303,   // lbu x6, 0x100(x0)
            0x10100383,   // lb  x7, 0x101(x0)
        });
        mem->Write(0x100, 0x80, AccessSize::Byte);
        mem->Write(0x101, 0x7F, AccessSize::Byte);
        Cpu cpu(std::move(mem));
        run("byte_loads", cpu, 3);

        check_reg("lb of 0x80", cpu, 5, 0xFFFFFF80);
        check_reg("lbu of 0x80", cpu, 6, 0x00000080);
        check_reg("lb of 0x7f", cpu, 7, 0x0000007F);
    }

    // Same for halves: lh sign-extends bit 15, lhu fills with zeros.
    void half_loads() {
        auto mem = with_program({
            0x10401283,   // lh  x5, 0x104(x0)
            0x10405303,   // lhu x6, 0x104(x0)
            0x10601383,   // lh  x7, 0x106(x0)
        });
        mem->Write(0x104, 0x8001, AccessSize::Half);
        mem->Write(0x106, 0x7FFF, AccessSize::Half);
        Cpu cpu(std::move(mem));
        run("half_loads", cpu, 3);

        check_reg("lh of 0x8001", cpu, 5, 0xFFFF8001);
        check_reg("lhu of 0x8001", cpu, 6, 0x00008001);
        check_reg("lh of 0x7fff", cpu, 7, 0x00007FFF);
    }

    // lw takes all four bytes, lowest address as the least significant byte.
    void word_load() {
        auto mem = with_program({
            0x10802283,   // lw x5, 0x108(x0)
        });
        mem->Write(0x108, 0xDE, AccessSize::Byte);   // byte by byte, so the test
        mem->Write(0x109, 0xAD, AccessSize::Byte);   // fixes the byte order itself
        mem->Write(0x10A, 0xBE, AccessSize::Byte);
        mem->Write(0x10B, 0xEF, AccessSize::Byte);
        Cpu cpu(std::move(mem));
        run("word_load", cpu, 1);

        check_reg("lw", cpu, 5, 0xEFBEADDE);
    }

    // Each load's address comes from the register the previous load filled,
    // so this only passes if:
    //   - rs1 is really read from the register file (not a placeholder),
    //   - a negative offset is added correctly,
    //   - the PC advances by 4, so all three instructions run in order.
    void address_from_previous_load() {
        auto mem = with_program({
            0x20002503,   // lw x10, 0x200(x0)     x10 = 0x304
            0xFFC52583,   // lw x11, -4(x10)       address 0x300, x11 = 0x400
            0x0045A603,   // lw x12, 4(x11)        address 0x404
        });
        mem->Write(0x200, 0x304, AccessSize::Word);
        mem->Write(0x300, 0x400, AccessSize::Word);
        mem->Write(0x404, 0x12345678, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("address_from_previous_load", cpu, 3);

        check_reg("base from lw", cpu, 10, 0x00000304);
        check_reg("negative offset", cpu, 11, 0x00000400);
        check_reg("positive offset", cpu, 12, 0x12345678);
    }

    // A load into x0 is legal but the result is thrown away.
    void load_into_x0_is_discarded() {
        auto mem = with_program({
            0x10802003,   // lw x0, 0x108(x0)
        });
        mem->Write(0x108, 0xDEADBEEF, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("load_into_x0_is_discarded", cpu, 1);

        check_reg("lw into x0", cpu, 0, 0);
    }

    // A load writes its destination register and nothing else.
    void load_touches_only_its_destination() {
        auto mem = with_program({
            0x10802283,   // lw x5, 0x108(x0)
        });
        mem->Write(0x108, 0xFFFFFFFF, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("load_touches_only_its_destination", cpu, 1);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            check_reg("other registers untouched", cpu, r, r == 5 ? 0xFFFFFFFF : 0);
        }
    }

    // Runs one test; an exception (e.g. a stub that isn't implemented yet)
    // counts as a failure instead of stopping the whole run.
    void run_test(const char* name, void (*test)()) {
        try {
            test();
        } catch (const std::exception& e) {
            ++failures;
            std::cerr << "FAIL " << name << ": threw: " << e.what() << "\n";
        }
    }
} // namespace

int main() {
    run_test("byte_loads", byte_loads);
    run_test("half_loads", half_loads);
    run_test("word_load", word_load);
    run_test("address_from_previous_load", address_from_previous_load);
    run_test("load_into_x0_is_discarded", load_into_x0_is_discarded);
    run_test("load_touches_only_its_destination", load_touches_only_its_destination);

    if (failures == 0) {
        std::cout << "load_test: all checks passed\n";
        return 0;
    }
    std::cerr << "load_test: " << failures << " check(s) failed\n";
    return 1;
}
