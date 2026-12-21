// test_instructions.h: one example instruction per opcode group (RV32I).
// Encodings checked against LLVM's RISC-V assembler (llvm-mc -triple=riscv32).
#pragma once
#include <cstdint>

namespace sim::test_inst {

    inline constexpr std::uint32_t kLoadLw       = 0x00852283;  // lw    x5, 8(x10)     I-type, Load
    inline constexpr std::uint32_t kMiscMemFence = 0x0FF0000F;  // fence iorw, iorw     MiscMem
    inline constexpr std::uint32_t kOpImmAddi    = 0xFFF30293;  // addi  x5, x6, -1     I-type, OpImm (negative imm)
    inline constexpr std::uint32_t kAuipc        = 0x12345397;  // auipc x7, 0x12345    U-type
    inline constexpr std::uint32_t kStoreSw      = 0xFE512E23;  // sw    x5, -4(x2)     S-type, Store (negative imm)
    inline constexpr std::uint32_t kOpAdd        = 0x007302B3;  // add   x5, x6, x7     R-type, Op (funct7 = 0x00)
    inline constexpr std::uint32_t kOpSub        = 0x407302B3;  // sub   x5, x6, x7     R-type, Op (funct7 = 0x20)
    inline constexpr std::uint32_t kLui          = 0xABCDE2B7;  // lui   x5, 0xABCDE    U-type
    inline constexpr std::uint32_t kBranchBeq    = 0xFE628CE3;  // beq   x5, x6, -8     B-type, Branch (backward)
    inline constexpr std::uint32_t kJalr         = 0x000280E7;  // jalr  x1, 0(x5)      I-type
    inline constexpr std::uint32_t kJal          = 0x010000EF;  // jal   x1, 16         J-type
    inline constexpr std::uint32_t kSystemEcall  = 0x00000073;  // ecall                System (imm = 0)
    inline constexpr std::uint32_t kSystemEbreak = 0x00100073;  // ebreak               System (imm = 1)

}  // namespace sim::test_inst