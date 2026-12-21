// Whole-CPU tests for OP (add, sub, sll, slt, sltu, xor, srl, sra, or, and):
// put a program in memory, call Cpu::Run() until it exits, then check the
// registers. See cpu_test_harness.h for how programs are set up and ended.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'sub x7, x5, x6' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// (it prints the bytes little-endian; the constants here are the 32-bit words).

#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>
#include "cpu_test_harness.h"
#include "instruction/alu.h"

using namespace sim;
using namespace cpu_test;

namespace {
    constexpr std::uint32_t kLoadX5 = 0x10002283;   // lw x5, 0x100(x0)
    constexpr std::uint32_t kLoadX6 = 0x10402303;   // lw x6, 0x104(x0)

    // All of these are "op x7, x5, x6".
    constexpr std::uint32_t kAdd  = 0x006283B3;
    constexpr std::uint32_t kSub  = 0x406283B3;
    constexpr std::uint32_t kSll  = 0x006293B3;
    constexpr std::uint32_t kSlt  = 0x0062A3B3;
    constexpr std::uint32_t kSltu = 0x0062B3B3;
    constexpr std::uint32_t kXor  = 0x0062C3B3;
    constexpr std::uint32_t kSrl  = 0x0062D3B3;
    constexpr std::uint32_t kSra  = 0x4062D3B3;
    constexpr std::uint32_t kOr   = 0x0062E3B3;
    constexpr std::uint32_t kAnd  = 0x0062F3B3;

    // Runs "op x7, x5, x6" with x5 = a and x6 = b, then checks every register:
    // x7 has the result, the operands are intact and nothing else changed.
    void check_op(const std::string& name, std::uint32_t op_x7_x5_x6,
                  std::uint32_t a, std::uint32_t b, std::uint32_t want) {
        auto mem = with_program({kLoadX5, kLoadX6, op_x7_x5_x6});
        mem->Write(0x100, a, AccessSize::Word);
        mem->Write(0x104, b, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run_without_stores(name, cpu);

        for (RegIndex r = 0; r < kNumRegisters; ++r) {
            std::uint32_t expected = 0;
            if (r == 5) expected = a;
            if (r == 6) expected = b;
            if (r == 7) expected = want;
            if (r == kA7) expected = kSyscallExit;   // set by the exit sequence
            check_reg(name, cpu, r, expected);
        }
    }

    void add_and_sub() {
        check_op("5 + 7",              kAdd, 5,          7,          12);
        check_op("5 + -7",             kAdd, 5,          0xFFFFFFF9, 0xFFFFFFFE);
        check_op("0xffffffff + 1",     kAdd, 0xFFFFFFFF, 1,          0);
        check_op("0x7fffffff + 1",     kAdd, 0x7FFFFFFF, 1,          0x80000000);
        check_op("7 - 5",              kSub, 7,          5,          2);
        check_op("5 - 7",              kSub, 5,          7,          0xFFFFFFFE);
        check_op("0x80000000 - 1",     kSub, 0x80000000, 1,          0x7FFFFFFF);
        check_op("0 - 0x80000000",     kSub, 0,          0x80000000, 0x80000000);
    }

    // The operands cover all four bit combinations (0/0, 0/1, 1/0, 1/1).
    void logic_ops() {
        check_op("xor", kXor, 0xFF00F0F0, 0x0FF0FF00, 0xF0F00FF0);
        check_op("or",  kOr,  0xFF00F0F0, 0x0FF0FF00, 0xFFF0FFF0);
        check_op("and", kAnd, 0xFF00F0F0, 0x0FF0FF00, 0x0F00F000);
    }

    // Pairs where the signed and unsigned answers differ, plus equal operands
    // (never less than) and the two ends of the signed range.
    void comparisons() {
        check_op("-5 < 3",                    kSlt,  0xFFFFFFFB, 3,          1);
        check_op("3 < -5",                    kSlt,  3,          0xFFFFFFFB, 0);
        check_op("-5 < -5",                   kSlt,  0xFFFFFFFB, 0xFFFFFFFB, 0);
        check_op("INT_MIN < INT_MAX",         kSlt,  0x80000000, 0x7FFFFFFF, 1);
        check_op("INT_MAX < INT_MIN",         kSlt,  0x7FFFFFFF, 0x80000000, 0);

        check_op("0xfffffffb <u 3",           kSltu, 0xFFFFFFFB, 3,          0);
        check_op("3 <u 0xfffffffb",           kSltu, 3,          0xFFFFFFFB, 1);
        check_op("7 <u 7",                    kSltu, 7,          7,          0);
        check_op("0x80000000 <u 0x7fffffff",  kSltu, 0x80000000, 0x7FFFFFFF, 0);
        check_op("0x7fffffff <u 0x80000000",  kSltu, 0x7FFFFFFF, 0x80000000, 1);
    }

    void shifts() {
        check_op("sll by 4",               kSll, 0x12345678, 4,  0x23456780);
        check_op("sll by 0",               kSll, 0x12345678, 0,  0x12345678);
        check_op("sll by 31",              kSll, 0x00000003, 31, 0x80000000);
        check_op("srl by 4 of negative",   kSrl, 0x80000010, 4,  0x08000001);
        check_op("srl by 31 of negative",  kSrl, 0x80000010, 31, 0x00000001);
        check_op("sra by 4 of negative",   kSra, 0x80000010, 4,  0xF8000001);
        check_op("sra by 31 of negative",  kSra, 0x80000010, 31, 0xFFFFFFFF);
        check_op("sra by 4 of positive",   kSra, 0x7FFFFFF0, 4,  0x07FFFFFF);
    }

    // Unlike the immediate shifts, rs2 can hold any value. Only its low five
    // bits are the shift amount; the rest are ignored.
    void shifts_use_low_five_bits_of_rs2() {
        check_op("sll by 32 (= 0)",          kSll, 0x12345678, 32,         0x12345678);
        check_op("sll by 36 (= 4)",          kSll, 0x12345678, 36,         0x23456780);
        check_op("sll by 0xffffffff (= 31)", kSll, 0x00000001, 0xFFFFFFFF, 0x80000000);
        check_op("srl by 32 (= 0)",          kSrl, 0x80000010, 32,         0x80000010);
        check_op("srl by 36 (= 4)",          kSrl, 0x80000010, 36,         0x08000001);
        check_op("srl by 0xffffffff (= 31)", kSrl, 0x80000010, 0xFFFFFFFF, 0x00000001);
        check_op("sra by 32 (= 0)",          kSra, 0x80000010, 32,         0x80000010);
        check_op("sra by 36 (= 4)",          kSra, 0x80000010, 36,         0xF8000001);
        check_op("sra by 0xffffffff (= 31)", kSra, 0x80000010, 0xFFFFFFFF, 0xFFFFFFFF);
    }

    // True if alu::eval(op, a, b) works at compile time. The compiler refuses
    // to evaluate undefined behaviour there, so this is false if eval relies
    // on any, even when the compiled program happens to give the right answer.
    template <AluOp op, RegisterValue a, RegisterValue b>
    concept WellDefined = requires {
        typename std::integral_constant<RegisterValue, alu::eval(op, a, b)>;
    };

    template <AluOp op>
    void check_well_defined(const std::string& name) {
        if (!WellDefined<op, 0x80000010, 31>) fail(name, "undefined behaviour with rs2 = 31");
        if (!WellDefined<op, 0x80000010, 32>) fail(name, "undefined behaviour with rs2 = 32");
        if (!WellDefined<op, 0x7FFFFFFF, 0xFFFFFFFF>) fail(name, "undefined behaviour with rs2 = 0xffffffff");
    }

    void alu_has_no_undefined_behaviour() {
        using enum AluOp;
        check_well_defined<Add>("Add");
        check_well_defined<Sub>("Sub");
        check_well_defined<Xor>("Xor");
        check_well_defined<Or>("Or");
        check_well_defined<And>("And");
        check_well_defined<ShiftLeftLogical>("ShiftLeftLogical");
        check_well_defined<ShiftRightLogical>("ShiftRightLogical");
        check_well_defined<ShiftRightArith>("ShiftRightArith");
        check_well_defined<SetLessThan>("SetLessThan");
        check_well_defined<SetLessThanU>("SetLessThanU");
    }

    // The same register as source and destination: the old value is read
    // before the new one is written.
    void source_is_also_destination() {
        auto mem = with_program({
            kLoadX5,      // x5 = 21
            kLoadX6,      // x6 = 0x1234
            0x005282B3,   // add x5, x5, x5
            0x40630333,   // sub x6, x6, x6
        });
        mem->Write(0x100, 21, AccessSize::Word);
        mem->Write(0x104, 0x1234, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run_without_stores("source_is_also_destination", cpu);

        check_reg("add x5, x5, x5", cpu, 5, 42);
        check_reg("sub x6, x6, x6", cpu, 6, 0);
    }

    // x0 reads as zero in either operand, which gives neg, snez and mv.
    // Writing it does nothing, and it still reads as zero afterwards.
    void x0_operands_and_destination() {
        auto mem = with_program({
            kLoadX5,      // x5 = 5
            0x00528033,   // add  x0, x5, x5
            0x405003B3,   // sub  x7, x0, x5     (neg)
            0x00503433,   // sltu x8, x0, x5     (snez)
            0x000034B3,   // sltu x9, x0, x0     (snez of zero)
            0x000285B3,   // add  x11, x5, x0    (copy)
        });
        mem->Write(0x100, 5, AccessSize::Word);
        Cpu cpu(std::move(mem));
        run_without_stores("x0_operands_and_destination", cpu);

        check_reg("add into x0", cpu, 0, 0);
        check_reg("neg", cpu, 7, 0xFFFFFFFB);
        check_reg("snez of 5", cpu, 8, 1);
        check_reg("snez of 0", cpu, 9, 0);
        check_reg("copy via add x0", cpu, 11, 5);
    }

    // A small program where each add needs the previous two results, ending
    // with the answer in a0 as the exit code.
    void fibonacci_exit_code() {
        auto mem = with_program({
            0x00100293,   // addi x5, x0, 1
            0x00100313,   // addi x6, x0, 1
            0x006283B3,   // add  x7, x5, x6     2
            0x00730433,   // add  x8, x6, x7     3
            0x008384B3,   // add  x9, x7, x8     5
            0x00940533,   // add  a0, x8, x9     8
        });
        Cpu cpu(std::move(mem));
        run_without_stores("fibonacci_exit_code", cpu);

        if (cpu.exit_code() != 8) {
            fail("fibonacci_exit_code", "exit_code() = " + std::to_string(cpu.exit_code()) + ", want 8");
        }
    }
} // namespace

int main() {
    run_test("add_and_sub", add_and_sub);
    run_test("logic_ops", logic_ops);
    run_test("comparisons", comparisons);
    run_test("shifts", shifts);
    run_test("shifts_use_low_five_bits_of_rs2", shifts_use_low_five_bits_of_rs2);
    run_test("alu_has_no_undefined_behaviour", alu_has_no_undefined_behaviour);
    run_test("source_is_also_destination", source_is_also_destination);
    run_test("x0_operands_and_destination", x0_operands_and_destination);
    run_test("fibonacci_exit_code", fibonacci_exit_code);
    return finish("reg_op_test");
}
