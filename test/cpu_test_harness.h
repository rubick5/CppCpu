#pragma once

// Shared helpers for whole-CPU tests: build a program in memory, call
// Cpu::Run() until it exits, and check registers. Failed checks are counted in
// `failures`; end main() with `return finish("name_of_test");`.

#include <cstdint>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include "cpu/cpu.h"
#include "memory/array_based_memory.h"

namespace cpu_test {
    // Must match the size of mem_arr_ in array_based_memory.h.
    inline constexpr sim::MemoryAddress kMemSize = 4096;

    inline constexpr sim::RegIndex kA7 = 17;                 // syscall number register
    inline constexpr std::uint32_t kSyscallExit = 93;        // Linux exit
    inline constexpr sim::MemoryAddress kExitNumberAddr = 0xF0;

    inline constexpr std::uint32_t kLoadExitNumber = 0x0F002883;   // lw a7, 0xF0(x0)
    inline constexpr std::uint32_t kEcall          = 0x00000073;   // ecall

    inline int failures = 0;

    inline void fail(const std::string& test, const std::string& what) {
        ++failures;
        std::cerr << "FAIL " << test << ": " << what << "\n";
    }

    inline std::string hex(std::uint32_t v) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "0x%08x", v);
        return buf;
    }

    inline void check_reg(const std::string& test, const sim::Cpu& cpu, sim::RegIndex reg, std::uint32_t want) {
        std::uint32_t got = cpu.register_file().Read(reg);
        if (got != want) {
            fail(test, "x" + std::to_string(reg) + " = " + hex(got) + ", want " + hex(want));
        }
    }

    // Memory with the program's instruction words at 0, 4, 8, ..., followed by
    // an exit (lw a7, 0xF0(x0); ecall) with 93 stored at 0xF0. Programs must
    // stay below 0xF0; tests put their own data at 0x100 and up.
    inline std::unique_ptr<sim::ArrayBasedMemory> with_program(std::initializer_list<std::uint32_t> program) {
        auto mem = std::make_unique<sim::ArrayBasedMemory>();
        sim::MemoryAddress addr = 0;
        for (std::uint32_t word : program) {
            mem->Write(addr, word, sim::AccessSize::Word);
            addr += 4;
        }
        mem->Write(addr, kLoadExitNumber, sim::AccessSize::Word);
        mem->Write(addr + 4, kEcall, sim::AccessSize::Word);
        mem->Write(kExitNumberAddr, kSyscallExit, sim::AccessSize::Word);
        return mem;
    }

    // One byte of memory a program is expected to have written.
    struct ByteAt {
        sim::MemoryAddress addr;
        std::uint8_t value;
    };

    // Runs the program until it exits, then checks all of memory: the bytes in
    // `written` must have those values and every other byte must be exactly as
    // it was before the run.
    //
    // If the program never exits, Run() never returns; the ctest timeout in
    // CMakePresets.json fails the test.
    inline void run_with_stores(const std::string& test, sim::Cpu& cpu, const std::vector<ByteAt>& written) {
        std::vector<std::uint8_t> want = cpu.memory().ReadRange(0, kMemSize);
        for (const ByteAt& byte : written) {
            want.at(byte.addr) = byte.value;
        }
        cpu.Run();
        std::vector<std::uint8_t> got = cpu.memory().ReadRange(0, kMemSize);

        if (!cpu.terminated()) {
            fail(test, "Run() returned but the cpu isn't terminated");
        } else if (cpu.GetStopReason() != sim::StopReason::Exit) {
            fail(test, "stopped by something other than the exit ecall (did the PC go astray?)");
        }
        int reported = 0;
        for (sim::MemoryAddress addr = 0; addr < kMemSize; ++addr) {
            if (got[addr] == want[addr]) continue;
            if (++reported > 8) {
                fail(test, "more wrong bytes in memory after that");
                return;
            }
            fail(test, "memory at " + hex(addr) + " = " + hex(got[addr]) + ", want " + hex(want[addr]));
        }
    }

    // For programs that never store: all of memory must be unchanged.
    inline void run_without_stores(const std::string& test, sim::Cpu& cpu) {
        run_with_stores(test, cpu, {});
    }

    // Runs one test; an exception (e.g. a stub that isn't implemented yet)
    // counts as a failure instead of stopping the whole run.
    inline void run_test(const char* name, void (*test)()) {
        try {
            test();
        } catch (const std::exception& e) {
            fail(name, std::string("threw: ") + e.what());
        }
    }

    // Prints the summary and gives main()'s return value.
    inline int finish(const char* test_program) {
        if (failures == 0) {
            std::cout << test_program << ": all checks passed\n";
            return 0;
        }
        std::cerr << test_program << ": " << failures << " check(s) failed\n";
        return 1;
    }
} // namespace cpu_test
