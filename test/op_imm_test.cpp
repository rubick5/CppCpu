// Whole-CPU tests for OP-IMM (addi, slti, sltiu, xori, ori, andi, slli, srli,
// srai): put a program in memory, call Cpu::Run() until it exits, then check
// the registers. Like load_test, every run also checks that memory is
// byte-for-byte unchanged, since none of these instructions touch memory.
//
// Programs start at address 0 (the Cpu's starting PC). with_program() adds an
// exit at the end of each one (a7 = 93, the Linux exit syscall, then ecall),
// so x17 ends up as 93 in every test. Values too wide for a 12-bit immediate
// are put in registers with lw from data at 0x100 and up (lui doesn't exist
// yet); the 93 itself is stored at 0xF0.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'srai x7, x5, 4' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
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

    // Runs the program until it exits, then checks that all of memory is
    // exactly as it was before the run.
    //
    // If the program never exits, Run() never returns; the ctest timeout in
    // CMakePresets.json fails the test.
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

    // addi with positive, negative and extreme 12-bit immediates. The second
    // instruction reads the first one's result, so this also checks that rs1
    // comes from the register file and that the PC moves on by 4.
    void addi_basics() {
        auto mem = with_program({
            0x00500293,   // addi x5, x0, 5
            0xFF928313,   // addi x6, x5, -7
            0x7FF00393,   // addi x7, x0, 2047
            0x80000413,   // addi x8, x0, -2048
        });
        Cpu cpu(std::move(mem));
        run("addi_basics", cpu);

        check_reg("addi 5", cpu, 5, 5);
        check_reg("addi 5 + -7", cpu, 6, 0xFFFFFFFE);
        check_reg("addi 2047", cpu, 7, 0x000007FF);
        check_reg("addi -2048", cpu, 8, 0xFFFFF800);
    }

    // Overflow wraps around silently, in both directions of the sign bit.
    void addi_wraps() {
        auto mem = with_program({
            0x10002283,   // lw   x5, 0x100(x0)    x5 = 0xFFFFFFFF
            0x00128313,   // addi x6, x5, 1
            0x10402383,   // lw   x7, 0x104(x0)    x7 = 0x7FFFFFFF
            0x00138413,   // addi x8, x7, 1
        });
        mem->Write(0x100, 0xFFFFFFFF, AccessSize::Word);
        mem->Write(0x104, 0x7FFFFFFF, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("addi_wraps", cpu);

        check_reg("0xFFFFFFFF + 1", cpu, 6, 0x00000000);
        check_reg("0x7FFFFFFF + 1", cpu, 8, 0x80000000);
    }

    // Writing x0 is legal but thrown away; nop (addi x0, x0, 0) changes nothing.
    void addi_into_x0_and_nop() {
        auto mem = with_program({
            0x00500013,   // addi x0, x0, 5
            0x00000013,   // nop
        });
        Cpu cpu(std::move(mem));
        run("addi_into_x0_and_nop", cpu);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t want = (r == kA7) ? kSyscallExit : 0;   // a7 set by the exit sequence
            check_reg("x0 write / nop leaves registers alone", cpu, r, want);
        }
    }

    // An OP-IMM writes its destination register and nothing else.
    void op_imm_touches_only_its_destination() {
        auto mem = with_program({
            0xFFB00293,   // addi x5, x0, -5
        });
        Cpu cpu(std::move(mem));
        run("op_imm_touches_only_its_destination", cpu);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t want = 0;
            if (r == 5) want = 0xFFFFFFFB;
            if (r == kA7) want = kSyscallExit;
            check_reg("other registers untouched", cpu, r, want);
        }
    }

    // The usual way a program sets its exit code: addi a0, x0, N.
    void exit_code_from_addi() {
        auto mem = with_program({
            0x02A00513,   // addi a0, x0, 42
        });
        Cpu cpu(std::move(mem));
        run("exit_code_from_addi", cpu);

        if (cpu.exit_code() != 42) {
            ++failures;
            std::cerr << "FAIL exit_code_from_addi: exit_code() = " << cpu.exit_code()
                      << ", want 42\n";
        }
    }

    // slti compares as signed: -5 is less than -4 and 0, not less than itself,
    // and 3 is not less than -1.
    void slti_is_signed() {
        auto mem = with_program({
            0xFFB00293,   // addi x5, x0, -5
            0xFFC2A313,   // slti x6, x5, -4
            0xFFB2A393,   // slti x7, x5, -5
            0x0002A413,   // slti x8, x5, 0
            0x00300493,   // addi x9, x0, 3
            0xFFF4A593,   // slti x11, x9, -1
            0x0044A613,   // slti x12, x9, 4
        });
        Cpu cpu(std::move(mem));
        run("slti_is_signed", cpu);

        check_reg("-5 < -4", cpu, 6, 1);
        check_reg("-5 < -5", cpu, 7, 0);
        check_reg("-5 < 0", cpu, 8, 1);
        check_reg("3 < -1", cpu, 11, 0);
        check_reg("3 < 4", cpu, 12, 1);
    }

    // sltiu compares as unsigned, but the immediate is still sign-extended
    // first: -1 becomes 0xFFFFFFFF, the largest unsigned value.
    void sltiu_is_unsigned_with_sign_extended_imm() {
        auto mem = with_program({
            0xFFB00293,   // addi  x5, x0, -5      x5 = 0xFFFFFFFB
            0x00300493,   // addi  x9, x0, 3
            0x0012B313,   // sltiu x6, x5, 1       (seqz)
            0x00103393,   // sltiu x7, x0, 1       (seqz)
            0xFFF4B413,   // sltiu x8, x9, -1
            0xFFF2B593,   // sltiu x11, x5, -1
            0x0032B613,   // sltiu x12, x5, 3
        });
        Cpu cpu(std::move(mem));
        run("sltiu_is_unsigned_with_sign_extended_imm", cpu);

        check_reg("seqz of nonzero", cpu, 6, 0);
        check_reg("seqz of zero", cpu, 7, 1);
        check_reg("3 <u 0xFFFFFFFF", cpu, 8, 1);
        check_reg("0xFFFFFFFB <u 0xFFFFFFFF", cpu, 11, 1);
        check_reg("0xFFFFFFFB <u 3", cpu, 12, 0);
    }

    // xori, ori and andi, with immediates that are sign-extended to 32 bits.
    void logic_ops() {
        auto mem = with_program({
            0x10002283,   // lw   x5, 0x100(x0)    x5 = 0x12345678
            0xFFF2C313,   // xori x6, x5, -1       (not)
            0x0F02E393,   // ori  x7, x5, 0xF0
            0x0FF2F413,   // andi x8, x5, 0xFF
            0xFF02F493,   // andi x9, x5, -16
            0x8002E593,   // ori  x11, x5, -2048
            0x7FF2C613,   // xori x12, x5, 0x7FF
        });
        mem->Write(0x100, 0x12345678, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("logic_ops", cpu);

        check_reg("xori -1", cpu, 6, 0xEDCBA987);
        check_reg("ori 0xF0", cpu, 7, 0x123456F8);
        check_reg("andi 0xFF", cpu, 8, 0x00000078);
        check_reg("andi -16", cpu, 9, 0x12345670);
        check_reg("ori -2048", cpu, 11, 0xFFFFFE78);
        check_reg("xori 0x7FF", cpu, 12, 0x12345187);
    }

    // slli fills the bottom with zeros and drops whatever leaves the top.
    void shift_left() {
        auto mem = with_program({
            0x10002283,   // lw   x5, 0x100(x0)    x5 = 0x12345678
            0x00429313,   // slli x6, x5, 4
            0x00029393,   // slli x7, x5, 0
            0x00100493,   // addi x9, x0, 1
            0x01F49593,   // slli x11, x9, 31
            0x01F29613,   // slli x12, x5, 31
        });
        mem->Write(0x100, 0x12345678, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("shift_left", cpu);

        check_reg("slli 4", cpu, 6, 0x23456780);
        check_reg("slli 0", cpu, 7, 0x12345678);
        check_reg("1 slli 31", cpu, 11, 0x80000000);
        check_reg("slli 31 of an even number", cpu, 12, 0x00000000);
    }

    // srli fills the top with zeros, srai with copies of the sign bit.
    // A non-negative value gives the same result either way.
    void shift_right() {
        auto mem = with_program({
            0x10002283,   // lw   x5, 0x100(x0)    x5 = 0x80000010
            0x0042D313,   // srli x6, x5, 4
            0x4042D393,   // srai x7, x5, 4
            0x41F2D413,   // srai x8, x5, 31
            0x01F2D493,   // srli x9, x5, 31
            0x10402583,   // lw   x11, 0x104(x0)   x11 = 0x7FFFFFF0
            0x4045D613,   // srai x12, x11, 4
            0x4002D693,   // srai x13, x5, 0
            0x0002D713,   // srli x14, x5, 0
        });
        mem->Write(0x100, 0x80000010, AccessSize::Word);
        mem->Write(0x104, 0x7FFFFFF0, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run("shift_right", cpu);

        check_reg("srli 4 of negative", cpu, 6, 0x08000001);
        check_reg("srai 4 of negative", cpu, 7, 0xF8000001);
        check_reg("srai 31 of negative", cpu, 8, 0xFFFFFFFF);
        check_reg("srli 31 of negative", cpu, 9, 0x00000001);
        check_reg("srai 4 of positive", cpu, 12, 0x07FFFFFF);
        check_reg("srai 0", cpu, 13, 0x80000010);
        check_reg("srli 0", cpu, 14, 0x80000010);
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
    run_test("addi_basics", addi_basics);
    run_test("addi_wraps", addi_wraps);
    run_test("addi_into_x0_and_nop", addi_into_x0_and_nop);
    run_test("op_imm_touches_only_its_destination", op_imm_touches_only_its_destination);
    run_test("exit_code_from_addi", exit_code_from_addi);
    run_test("slti_is_signed", slti_is_signed);
    run_test("sltiu_is_unsigned_with_sign_extended_imm", sltiu_is_unsigned_with_sign_extended_imm);
    run_test("logic_ops", logic_ops);
    run_test("shift_left", shift_left);
    run_test("shift_right", shift_right);

    if (failures == 0) {
        std::cout << "op_imm_test: all checks passed\n";
        return 0;
    }
    std::cerr << "op_imm_test: " << failures << " check(s) failed\n";
    return 1;
}
