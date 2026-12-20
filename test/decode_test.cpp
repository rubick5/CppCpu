// Tests for decode(). Every encoding below came from LLVM's RISC-V assembler:
//   echo 'lw x5, 8(x10)' | llvm-mc -triple=riscv32 -show-encoding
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
        field("dest",        got->dest,                                    want.dest);
        field("src",         got->src,                                     want.src);
        field("src_offset",  got->src_offset,                              want.src_offset);
        field("access_size", static_cast<long long>(got->access_size),     static_cast<long long>(want.access_size));
        field("zero_extend", got->zero_extend,                             want.zero_extend);
    }

    void check_illegal(const char* name, std::uint32_t bits) {
        Instruction got = decode(bits);
        if (!std::holds_alternative<IllegalInstruction>(got)) {
            fail(name, "expected IllegalInstruction, got variant index " + std::to_string(got.index()));
        }
    }

    // ---- loads ------------------------------------------------------------

    void load_each_width_and_signedness() {
        //          name             encoding     dest src offset size              zero_extend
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
} // namespace

int main() {
    load_each_width_and_signedness();
    load_offset_sign_extension();
    load_register_edges();
    load_reserved_funct3_is_illegal();

    if (failures == 0) {
        std::cout << "decode_test: all checks passed\n";
        return 0;
    }
    std::cerr << "decode_test: " << failures << " check(s) failed\n";
    return 1;
}
