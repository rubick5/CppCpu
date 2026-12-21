// Whole-CPU tests for loads: put a program and its data in memory, call
// Cpu::Run() until the program exits, then check the registers. Every run also
// checks that memory is byte-for-byte unchanged, since loads only read it.
//
// Programs start at address 0 (the Cpu's starting PC). with_program() adds an
// exit at the end of each one (a7 = 93, the Linux exit syscall, then ecall),
// so x17 ends up as 93 in every test. Data lives at 0x100 and up, well clear
// of the code; the 93 itself is stored at 0xF0.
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

    constexpr RegIndex kA7 = 17;                  // syscall number register
    constexpr std::uint32_t kSyscallExit = 93;    // Linux exit
    constexpr MemoryAddress kExitNumberAddr = 0xF0;

    constexpr std::uint32_t kLoadExitNumber = 0x0F002883;   // lw a7, 0xF0(x0)
    constexpr std::uint32_t kEcall          = 0x00000073;   // ecall

    // Memory with the program's instruction words at 0, 4, 8, ..., followed by
    // an exit (lw a7, 0xF0(x0); ecall) with 93 stored at 0xF0.
    // The test adds its data with Write() before handing it to the Cpu.
    std::unique_ptr<ArrayBasedMemory> with_program(std::initializer_list<std::uint32_t> program) {
        auto mem = std::make_unique<ArrayBasedMemory>();
        MemoryAddress addr = 0;
        for (std::uint32_t word : program) {
            mem->Write(addr, word, AccessSize::Word);
            addr += 4;
        }
        mem->Write(addr, kLoadExitNumber, AccessSize::Word);
        mem->Write(addr + 4, kEcall, AccessSize::Word);
        mem->Write(kExitNumberAddr, kSyscallExit, AccessSize::Word);
        return mem;
    }

    // Runs the program until it exits. Loads only read memory, so every test
    // also checks that all of memory (program and data) is exactly as it was
    // before the run.
    //
    // If the program never exits (e.g. a trap that doesn't halt yet), Run()
    // never returns; the ctest timeout in CMakePresets.json fails the test.
    void run(const char* test, Cpu& cpu) {
        std::vector<std::uint8_t> before = cpu.memory().ReadRange(0, kMemSize);
        cpu.Run();
        std::vector<std::uint8_t> after = cpu.memory().ReadRange(0, kMemSize);

        if (!cpu.terminated()) {
            ++failures;
            std::cerr << "FAIL " << test << ": Run() returned but the cpu isn't terminated\n";
        }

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
        run("byte_loads", cpu);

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
        run("half_loads", cpu);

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
        run("word_load", cpu);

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
        run("address_from_previous_load", cpu);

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
        run("load_into_x0_is_discarded", cpu);

        check_reg("lw into x0", cpu, 0, 0);
    }

    // A load writes its destination register and nothing else.
    void load_touches_only_its_destination() {
        auto mem = with_program({
            0x10802283,   // lw x5, 0x108(x0)
        });
        mem->Write(0x108, 0xFFFFFFFF, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("load_touches_only_its_destination", cpu);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t want = 0;
            if (r == 5) want = 0xFFFFFFFF;
            if (r == kA7) want = kSyscallExit;   // set by the exit sequence
            check_reg("other registers untouched", cpu, r, want);
        }
    }

    // The exit code is whatever is in a0 (x10) when the exit ecall runs.
    void exit_code_comes_from_a0() {
        auto mem = with_program({
            0x10802503,   // lw a0, 0x108(x0)
        });
        mem->Write(0x108, 42, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("exit_code_comes_from_a0", cpu);

        if (cpu.exit_code() != 42) {
            ++failures;
            std::cerr << "FAIL exit_code_comes_from_a0: exit_code() = " << cpu.exit_code()
                      << ", want 42\n";
        }
    }

    // Nothing after the exit ecall runs.
    void run_stops_at_exit() {
        auto mem = with_program({});   // just the exit: lw a7 at 0x0, ecall at 0x4
        mem->Write(0x8, 0x10802303, AccessSize::Word);   // lw x6, 0x108(x0), after the ecall
        mem->Write(0x108, 0xDEADBEEF, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("run_stops_at_exit", cpu);

        check_reg("load after exit ecall didn't run", cpu, 6, 0);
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
    run_test("exit_code_comes_from_a0", exit_code_comes_from_a0);
    run_test("run_stops_at_exit", run_stops_at_exit);

    if (failures == 0) {
        std::cout << "load_test: all checks passed\n";
        return 0;
    }
    std::cerr << "load_test: " << failures << " check(s) failed\n";
    return 1;
}
