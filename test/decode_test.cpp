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

    void check_reg_op(const char* name, std::uint32_t bits, RegOp want) {
        Instruction got_instr = decode(bits);
        const RegOp* got = std::get_if<RegOp>(&got_instr);
        if (got == nullptr) {
            fail(name, "did not decode to a RegOp (variant index " + std::to_string(got_instr.index()) + ")");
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
        field("rs2", got->rs2, want.rs2);
        field("rd",  got->rd,  want.rd);
    }

    void check_store(const char* name, std::uint32_t bits, Store want) {
        Instruction got_instr = decode(bits);
        const Store* got = std::get_if<Store>(&got_instr);
        if (got == nullptr) {
            fail(name, "did not decode to a Store (variant index " + std::to_string(got_instr.index()) + ")");
            return;
        }
        auto field = [&](const char* field_name, long long g, long long w) {
            if (g != w) {
                fail(name, std::string(field_name) + " = " + std::to_string(g) + ", want " + std::to_string(w));
            }
        };
        field("rs1",         got->rs1,                                 want.rs1);
        field("imm",         got->imm,                                 want.imm);
        field("rs2",         got->rs2,                                 want.rs2);
        field("access_size", static_cast<long long>(got->access_size), static_cast<long long>(want.access_size));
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

    // ---- stores -----------------------------------------------------------
    // Store initializers are {rs1 (base), imm, rs2 (value), access_size}.
    // S-type splits the offset: imm[11:5] is in bits 31:25 and imm[4:0] in
    // bits 11:7 (where loads keep rd).

    void store_each_width() {
        using enum AccessSize;
        check_store("sb x5, 8(x10)",   0x00550423, {10, 8,  5, Byte});
        check_store("sh x6, 2(x11)",   0x00659123, {11, 2,  6, Half});
        check_store("sw x7, 12(x12)",  0x00762623, {12, 12, 7, Word});
    }

    // Each half of the split offset on its own, then both together with
    // alternating bit patterns, so a bit put in the wrong place shows up.
    void store_offset_halves() {
        using enum AccessSize;
        check_store("sw x5, 0(x10)",      0x00552023, {10, 0,     5, Word});
        check_store("sw x5, 1(x10)",      0x005520A3, {10, 1,     5, Word});   // lowest bit of imm[4:0]
        check_store("sw x5, 31(x10)",     0x00552FA3, {10, 31,    5, Word});   // all of imm[4:0]
        check_store("sw x5, 32(x10)",     0x02552023, {10, 32,    5, Word});   // lowest bit of imm[11:5]
        check_store("sw x5, 0x7E0(x10)",  0x7E552023, {10, 0x7E0, 5, Word});   // imm[10:5], not the sign
        check_store("sw x5, 0x555(x10)",  0x54552AA3, {10, 0x555, 5, Word});
        check_store("sw x5, 0x2AA(x10)",  0x2A552523, {10, 0x2AA, 5, Word});
    }

    // Bit 31 is the sign of the whole 12-bit offset.
    void store_offset_sign_extension() {
        using enum AccessSize;
        check_store("sw x1, -1(x2)",      0xFE112FA3, {2,  -1,    1,  Word});
        check_store("sw x3, 2047(x4)",    0x7E322FA3, {4,  2047,  3,  Word});
        check_store("sw x9, -2048(x14)",  0x80972023, {14, -2048, 9,  Word});
        check_store("sb x31, -4(x0)",     0xFFF00E23, {0,  -4,    31, Byte});
    }

    // x0 and x31 in each register slot, and the same register as both base
    // and value (legal: it stores the base address itself).
    void store_register_edges() {
        using enum AccessSize;
        check_store("sw x0, 0(x31)",   0x000FA023, {31, 0, 0,  Word});
        check_store("sw x31, 0(x0)",   0x01F02023, {0,  0, 31, Word});
        check_store("sw x10, 4(x10)",  0x00A52223, {10, 4, 10, Word});
    }

    // funct3 = 3 is sd (RV64 only); 4 to 7 are unused.
    void store_reserved_funct3_is_illegal() {
        check_illegal("sd x5, 8(x10)  (RV64 only, funct3=3)", 0x00553423);
        check_illegal("store with funct3=4",                  0x00554423);
        check_illegal("store with funct3=5",                  0x00555423);
        check_illegal("store with funct3=6",                  0x00556423);
        check_illegal("store with funct3=7",                  0x00557423);
    }

    // ---- register-register ALU ops (OP) -----------------------------------
    // RegOp initializers are {op, rs1, rs2, rd}.

    // Three different registers each time, so any two swapped fields show up.
    void reg_op_each_operation() {
        using enum AluOp;
        check_reg_op("add x5, x6, x7",     0x007302B3, {Add,               6,  7,  5});
        check_reg_op("sub x8, x9, x10",    0x40A48433, {Sub,               9,  10, 8});
        check_reg_op("sll x11, x12, x13",  0x00D615B3, {ShiftLeftLogical,  12, 13, 11});
        check_reg_op("slt x14, x15, x16",  0x0107A733, {SetLessThan,       15, 16, 14});
        check_reg_op("sltu x17, x18, x19", 0x013938B3, {SetLessThanU,      18, 19, 17});
        check_reg_op("xor x20, x21, x22",  0x016ACA33, {Xor,               21, 22, 20});
        check_reg_op("srl x23, x24, x25",  0x019C5BB3, {ShiftRightLogical, 24, 25, 23});
        check_reg_op("sra x26, x27, x28",  0x41CDDD33, {ShiftRightArith,   27, 28, 26});
        check_reg_op("or x29, x30, x31",   0x01FF6EB3, {Or,                30, 31, 29});
        check_reg_op("and x1, x2, x3",     0x003170B3, {And,               2,  3,  1});
    }

    // x0 and x31 in each register slot, and one register used for all three.
    void reg_op_register_edges() {
        using enum AluOp;
        check_reg_op("add x0, x31, x1",    0x001F8033, {Add,          31, 1,  0});
        check_reg_op("sub x31, x0, x16",   0x41000FB3, {Sub,          0,  16, 31});
        check_reg_op("sltu x10, x0, x11",  0x00B03533, {SetLessThanU, 0,  11, 10});   // snez
        check_reg_op("xor x5, x5, x5",     0x0052C2B3, {Xor,          5,  5,  5});
    }

    // funct7 = 0x20 only means something for sub and sra.
    void reg_op_alternate_funct7_is_illegal_elsewhere() {
        check_illegal("sll with funct7=0x20",  0x407312B3);
        check_illegal("slt with funct7=0x20",  0x407322B3);
        check_illegal("sltu with funct7=0x20", 0x407332B3);
        check_illegal("xor with funct7=0x20",  0x407342B3);
        check_illegal("or with funct7=0x20",   0x407362B3);
        check_illegal("and with funct7=0x20",  0x407372B3);
    }

    // funct7 = 1 is the M extension (multiply/divide), which RV32I doesn't
    // have. The rest are unused, with one bit off from add, srl or sra.
    void reg_op_other_funct7_is_illegal() {
        check_illegal("mul x5, x6, x7  (M extension)", 0x027302B3);
        check_illegal("div x5, x6, x7  (M extension)", 0x027342B3);
        check_illegal("divu x5, x6, x7 (M extension)", 0x027352B3);
        check_illegal("add with funct7=0x40",          0x807302B3);
        check_illegal("srl with funct7=0x10",          0x207352B3);
        check_illegal("sra with funct7=0x21",          0x427352B3);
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
    store_each_width();
    store_offset_halves();
    store_offset_sign_extension();
    store_register_edges();
    store_reserved_funct3_is_illegal();
    reg_op_each_operation();
    reg_op_register_edges();
    reg_op_alternate_funct7_is_illegal_elsewhere();
    reg_op_other_funct7_is_illegal();

    if (failures == 0) {
        std::cout << "decode_test: all checks passed\n";
        return 0;
    }
    std::cerr << "decode_test: " << failures << " check(s) failed\n";
    return 1;
}
