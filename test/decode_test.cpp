// Tests for decode(). Every encoding below came from LLVM's RISC-V assembler:
//   echo 'lw x5, 8(x10)' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// and the illegal ones were checked with llvm-mc --disassemble, which
// reports them as invalid RV32 encodings.
// (it prints the bytes little-endian; the constants here are the 32-bit words).
//
// Each check reports what's wrong and keeps going; main() returns non-zero if
// anything failed, which is what ctest looks at.

#include <cstdint>
#include <iostream>
#include <string>
#include <variant>
#include "cpu/decode.h"
#include "test_instructions.h"

using namespace sim;

namespace {
    int failures = 0;

    void fail(const char* name, const std::string& what) {
        ++failures;
        std::cerr << "FAIL " << name << ": " << what << "\n";
    }

    // Field-by-field compare, so a failure says exactly which field is wrong.
    void check_load(const char* name, std::uint32_t bits, Load want) {
        Instruction got_instr = decode(bits);
        const Load* got = std::get_if<Load>(&got_instr);
        if (got == nullptr) {
            fail(name, "did not decode to a Load (variant index " + std::to_string(got_instr.index()) + ")");
            return;
        }
        auto field = [&](const char* field_name, long long g, long long w) {
            if (g != w) {
                fail(name, std::string(field_name) + " = " + std::to_string(g) + ", want " + std::to_string(w));
            }
        };
        field("rd",          got->rd,                                      want.rd);
        field("rs1",         got->rs1,                                     want.rs1);
        field("imm",         got->imm,                                     want.imm);
        field("access_size", static_cast<long long>(got->access_size),     static_cast<long long>(want.access_size));
        field("zero_extend", got->zero_extend,                             want.zero_extend);
    }

    const char* alu_name(AluOp op) {
        switch (op) {
            case AluOp::Add:               return "Add";
            case AluOp::Sub:               return "Sub";
            case AluOp::Xor:               return "Xor";
            case AluOp::Or:                return "Or";
            case AluOp::And:               return "And";
            case AluOp::ShiftLeftLogical:  return "ShiftLeftLogical";
            case AluOp::ShiftRightLogical: return "ShiftRightLogical";
            case AluOp::ShiftRightArith:   return "ShiftRightArith";
            case AluOp::SetLessThan:       return "SetLessThan";
            case AluOp::SetLessThanU:      return "SetLessThanU";
        }
        return "unknown AluOp";
    }

    void check_reg_op_imm(const char* name, std::uint32_t bits, RegOpImm want) {
        Instruction got_instr = decode(bits);
        const RegOpImm* got = std::get_if<RegOpImm>(&got_instr);
        if (got == nullptr) {
            fail(name, "did not decode to a RegOpImm (variant index " + std::to_string(got_instr.index()) + ")");
            return;
        }
        if (got->op != want.op) {
            fail(name, std::string("op = ") + alu_name(got->op) + ", want " + alu_name(want.op));
        }
        auto field = [&](const char* field_name, long long g, long long w) {
            if (g != w) {
                fail(name, std::string(field_name) + " = " + std::to_string(g) + ", want " + std::to_string(w));
            }
        };
        field("rs1", got->rs1, want.rs1);
        field("rd",  got->rd,  want.rd);
        field("imm", got->imm, want.imm);
    }

    void check_illegal(const char* name, std::uint32_t bits) {
        Instruction got = decode(bits);
        if (!std::holds_alternative<IllegalInstruction>(got)) {
            fail(name, "expected IllegalInstruction, got variant index " + std::to_string(got.index()));
        }
    }

    // ---- loads ------------------------------------------------------------

    void load_each_width_and_signedness() {
        //          name             encoding     rd   rs1 imm    size              zero_extend
        check_load("lb x5, 8(x10)",   0x00850283, {5,  10, 8, AccessSize::Byte, false});
        check_load("lh x6, 2(x11)",   0x00259303, {6,  11, 2, AccessSize::Half, false});
        check_load("lw x5, 8(x10)",   test_inst::kLoadLw,
                                                  {5,  10, 8, AccessSize::Word, false});
        check_load("lbu x7, 0(x12)",  0x00064383, {7,  12, 0, AccessSize::Byte, true});
        check_load("lhu x8, 6(x13)",  0x0066D403, {8,  13, 6, AccessSize::Half, true});
    }

    // The 12-bit offset is sign-extended: check -1 and both ends of its range.
    void load_offset_sign_extension() {
        check_load("lw x1, -1(x2)",      0xFFF12083, {1, 2,  -1,    AccessSize::Word, false});
        check_load("lw x3, 2047(x4)",    0x7FF22183, {3, 4,  2047,  AccessSize::Word, false});
        check_load("lw x9, -2048(x14)",  0x80072483, {9, 14, -2048, AccessSize::Word, false});
        check_load("lb x31, -4(x0)",     0xFFC00F83, {31, 0, -4,    AccessSize::Byte, false});
    }

    // x0 as the destination is a legal encoding (the result is just discarded),
    // and x31 checks the top register number decodes.
    void load_register_edges() {
        check_load("lw x0, 0(x31)", 0x000FA003, {0, 31, 0, AccessSize::Word, false});
    }

    // funct3 = 3 and 6 are ld and lwu, which only exist in RV64; 7 is unused.
    void load_reserved_funct3_is_illegal() {
        check_illegal("ld x5, 8(x10)  (RV64 only, funct3=3)", 0x00853283);
        check_illegal("lwu x5, 8(x10) (RV64 only, funct3=6)", 0x00856283);
        check_illegal("load with funct3=7",                   0x00857283);
    }

    // ---- register-immediate ALU ops (OP-IMM) ------------------------------
    // RegOpImm initializers are {op, rs1, rd, imm}.

    void op_imm_each_operation() {
        using enum AluOp;
        check_reg_op_imm("addi x5, x6, -1",     0xFFF30293, {Add,          6,  5,  -1});
        check_reg_op_imm("xori x5, x6, -1",     0xFFF34293, {Xor,          6,  5,  -1});
        check_reg_op_imm("ori x9, x10, 2047",   0x7FF56493, {Or,           10, 9,  2047});
        check_reg_op_imm("andi x11, x12, -16",  0xFF067593, {And,          12, 11, -16});
        check_reg_op_imm("slti x13, x14, -5",   0xFFB72693, {SetLessThan,  14, 13, -5});
        check_reg_op_imm("sltiu x15, x16, 1",   0x00183793, {SetLessThanU, 16, 15, 1});
    }

    // The immediate is sign-extended for every OP-IMM instruction, sltiu
    // included: "unsigned" only changes how effect_from compares.
    void op_imm_immediate_sign_extension() {
        using enum AluOp;
        check_reg_op_imm("addi x5, x6, 2047",   0x7FF30293, {Add,          6,  5,  2047});
        check_reg_op_imm("addi x7, x8, -2048",  0x80040393, {Add,          8,  7,  -2048});
        check_reg_op_imm("sltiu x17, x18, -1",  0xFFF93893, {SetLessThanU, 18, 17, -1});
        check_reg_op_imm("nop (addi x0, x0, 0)", 0x00000013, {Add,         0,  0,  0});
    }

    // Shifts: imm holds just the shift amount (imm[4:0]); imm[11:5] picks
    // logical vs arithmetic and must not leak into the amount.
    void op_imm_shifts() {
        using enum AluOp;
        check_reg_op_imm("slli x5, x6, 31",     0x01F31293, {ShiftLeftLogical,  6, 5,  31});
        check_reg_op_imm("slli x1, x2, 0",      0x00011093, {ShiftLeftLogical,  2, 1,  0});
        check_reg_op_imm("srli x5, x6, 3",      0x00335293, {ShiftRightLogical, 6, 5,  3});
        check_reg_op_imm("srai x5, x6, 3",      0x40335293, {ShiftRightArith,   6, 5,  3});
        check_reg_op_imm("srai x31, x1, 31",    0x41F0DF93, {ShiftRightArith,   1, 31, 31});
    }

    // On RV32 the shift's imm[11:5] must be exactly 0x00 (slli, srli) or
    // 0x20 (srai). Bit 25 set would be a 6-bit shift amount, which only
    // exists on RV64. llvm-mc rejects all of these as RV32 encodings.
    void op_imm_bad_shift_encodings_are_illegal() {
        check_illegal("slli with imm[11:5]=0x20",           0x40031293);
        check_illegal("slli x5, x6, 32 (RV64 only)",        0x02031293);
        check_illegal("srli x5, x6, 32 (RV64 only)",        0x02035293);
        check_illegal("srai x5, x6, 32 (RV64 only)",        0x42035293);
        check_illegal("srli with imm[11:5]=0x10",           0x20035293);
    }
} // namespace

int main() {
    load_each_width_and_signedness();
    load_offset_sign_extension();
    load_register_edges();
    load_reserved_funct3_is_illegal();
    op_imm_each_operation();
    op_imm_immediate_sign_extension();
    op_imm_shifts();
    op_imm_bad_shift_encodings_are_illegal();

    if (failures == 0) {
        std::cout << "decode_test: all checks passed\n";
        return 0;
    }
    std::cerr << "decode_test: " << failures << " check(s) failed\n";
    return 1;
}
