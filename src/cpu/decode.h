#pragma once
#include <cstdint>
#include "instruction/instruction.h"
#include "util/bits.h"

namespace sim {
    Instruction decode(std::uint32_t instr);
}

namespace sim::fields {

    using bits::extract_bits;
    using bits::sign_extend;

    // ---- Plain fields (positions are the same in every format that has them) ----
    constexpr std::uint32_t opcode(std::uint32_t i) { return extract_bits(i, 6, 0); }
    constexpr std::uint32_t rd(std::uint32_t i)     { return extract_bits(i, 11, 7); }
    constexpr std::uint32_t funct3(std::uint32_t i) { return extract_bits(i, 14, 12); }
    constexpr std::uint32_t rs1(std::uint32_t i)    { return extract_bits(i, 19, 15); }
    constexpr std::uint32_t rs2(std::uint32_t i)    { return extract_bits(i, 24, 20); }
    constexpr std::uint32_t funct7(std::uint32_t i) { return extract_bits(i, 31, 25); }

    // Shift amount for slli/srli/srai: unsigned, low 5 bits of the I-immediate.
    // (srai is told apart from srli by funct7 == 0x20, i.e. bits 31:25.)
    constexpr std::uint32_t shamt(std::uint32_t i)  { return extract_bits(i, 24, 20); }

    // ---- Immediates (all returned sign-extended to 32 bits) ----

    // I-type: imm[11:0] = inst[31:20]
    constexpr std::int32_t immI(std::uint32_t i) {
      return sign_extend(extract_bits(i, 31, 20), 12);
    }

    // S-type: imm[11:5] = inst[31:25], imm[4:0] = inst[11:7]
    constexpr std::int32_t immS(std::uint32_t i) {
      const std::uint32_t imm = (extract_bits(i, 31, 25) << 5)
                              |  extract_bits(i, 11, 7);
      return sign_extend(imm, 12);
    }

    // B-type: imm[12|10:5] = inst[31:25], imm[4:1|11] = inst[11:7], imm[0] = 0
    constexpr std::int32_t immB(std::uint32_t i) {
      const std::uint32_t imm = (extract_bits(i, 31, 31) << 12)
                              | (extract_bits(i, 30, 25) << 5)
                              | (extract_bits(i, 11, 8)  << 1)
                              | (extract_bits(i, 7, 7)   << 11);
      return sign_extend(imm, 13);
    }

    // U-type: imm[31:12] = inst[31:12], low 12 bits zero.
    // Returns the value already in place (i.e. "imm << 12" from the reference card).
    constexpr std::int32_t immU(std::uint32_t i) {
      return static_cast<std::int32_t>(i & 0xFFFFF000u);
    }

    // J-type: imm[20|10:1|11|19:12] = inst[31:12], imm[0] = 0
    constexpr std::int32_t immJ(std::uint32_t i) {
      const std::uint32_t imm = (extract_bits(i, 31, 31) << 20)
                              | (extract_bits(i, 30, 21) << 1)
                              | (extract_bits(i, 20, 20) << 11)
                              | (extract_bits(i, 19, 12) << 12);
      return sign_extend(imm, 21);
    }

    // ---- Compile-time checks (encodings verified with llvm-mc) ----
    // lw x5, 8(x10)
    static_assert(opcode(0x00852283) == 0b0000011);
    static_assert(rd(0x00852283) == 5 && funct3(0x00852283) == 2 && rs1(0x00852283) == 10);
    static_assert(immI(0x00852283) == 8);
    // addi x5, x6, -1
    static_assert(immI(0xFFF30293) == -1);
    // sw x5, -4(x2)
    static_assert(rs1(0xFE512E23) == 2 && rs2(0xFE512E23) == 5 && immS(0xFE512E23) == -4);
    // sub x5, x6, x7
    static_assert(funct7(0x407302B3) == 0x20 && rs2(0x407302B3) == 7);
    // beq x5, x6, -8
    static_assert(immB(0xFE628CE3) == -8);
    // lui x5, 0xABCDE
    static_assert(static_cast<std::uint32_t>(immU(0xABCDE2B7)) == 0xABCDE000u);
    // jal x1, 16
    static_assert(rd(0x010000EF) == 1 && immJ(0x010000EF) == 16);
    // srai x5, x6, 3
    static_assert(shamt(0x40335293) == 3 && funct7(0x40335293) == 0x20);

}  // namespace sim::fields