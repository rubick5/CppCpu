#include <cstdint>
#include <stdexcept>
#include "decode.h"
#include "instruction/instruction.h"
#include "util/bits.h"

/**
PLAN: We will, one instruction at a time, implement the minimum amount
of stuff across the codebase needed to make that instruction work on the cpu's
memory!!! What does this mean? Take addi for example: we will make it so that
we can decode the instruction addi, then we will implement the conversion
into the appropriate Effect instance, then we will implement the execution of that
particular effect to complete the full pipeline then we can test it by having some
test commands and observing the effects on the cpu memory!!!

*/

namespace sim {
    enum class Opcode : std::uint8_t {
        Load     = 0b0000011,  // lb, lh, lw, lbu, lhu           (I-type)
        MiscMem  = 0b0001111,  // fence                          (FENCE)
        RegOpImm = 0b0010011,  // addi, xori, ori, andi, slli, srli, srai, slti, sltiu  (I-type)
        Auipc    = 0b0010111,  // auipc                          (U-type)
        Store    = 0b0100011,  // sb, sh, sw                     (S-type)
        RegOp    = 0b0110011,  // add, sub, xor, or, and, sll, srl, sra, slt, sltu  (R-type)
        Lui      = 0b0110111,  // lui                            (U-type)
        Branch   = 0b1100011,  // beq, bne, blt, bge, bltu, bgeu (B-type)
        Jalr     = 0b1100111,  // jalr                           (I-type)
        Jal      = 0b1101111,  // jal                            (J-type)
        System   = 0b1110011,  // ecall, ebreak                  (I-type)
    };

    // Per-opcode decoders, called from decode() below. Internal to this file.
    // STUBS: each throws until it's implemented.
    namespace {
        std::optional<Load> decode_load(std::uint32_t instr) {
            std::uint32_t rd = fields::rd(instr);
            std::uint32_t funct3 = fields::funct3(instr);
            std::uint32_t rs1 = fields::rs1(instr);
            std::int32_t imm = fields::immI(instr);
            
            AccessSize access_size;
            bool zero_extend = false;

            switch (funct3) {
                case 0: // load byte
                    access_size = AccessSize::Byte;
                    break;
                case 1: // load half
                    access_size = AccessSize::Half;
                    break;
                case 2: // load word
                    access_size = AccessSize::Word;
                    break;
                case 4: // load byte (unsigned)
                    access_size = AccessSize::Byte;
                    zero_extend = true;
                    break;
                case 5: // load half (unsigned)
                    access_size = AccessSize::Half;
                    zero_extend = true;
                    break;
                default:
                    return std::nullopt;
            }

            return Load {
                .rd = reg_from_uint32(rd),
                .rs1 = reg_from_uint32(rs1),
                .imm = imm_from_int32(imm),
                .access_size = access_size,
                .zero_extend = zero_extend,
            };
        }

        std::optional<RegOpImm> decode_reg_op_imm(std::uint32_t instr) {
            std::uint32_t rs1 = fields::rs1(instr);
            std::uint32_t rd = fields::rd(instr);
            std::int32_t imm = fields::immI(instr);
            std::uint32_t funct3 = fields::funct3(instr);
            AluOp op;
            switch (funct3) {
                case 0: // addi
                    op = AluOp::Add;
                    break;
                case 4: // xori
                    op = AluOp::Xor;
                    break;
                case 6: // ori
                    op = AluOp::Or;
                    break;
                case 7: // andi
                    op = AluOp::And;
                    break;
                case 1: // slli
                    if (fields::funct7(instr) != 0) {
                        return std::nullopt;
                    }
                    imm = fields::shamt(instr);
                    op = AluOp::ShiftLeftLogical;
                    break;
                case 5: // srli or srai
                    {
                        // shift right logical or shift right arith possible
                        imm = fields::shamt(instr); // shouldn't change anything but is good
                        std::uint32_t funct7 = fields::funct7(instr);
                        if (funct7 == 0x0) {
                            op = AluOp::ShiftRightLogical;
                        } else if (funct7 == 0x20) {
                            op = AluOp::ShiftRightArith;
                        } else {
                            return std::nullopt;
                        }
                        break;
                    }
                case 2: // slti
                    op = AluOp::SetLessThan;
                    break;
                case 3: // sltiu
                    op = AluOp::SetLessThanU;
                    break;
                default:
                    return std::nullopt;
            }

            return RegOpImm {
                .op = op,
                .rs1 = reg_from_uint32(rs1),
                .rd = reg_from_uint32(rd),
                .imm = static_cast<Immediate>(imm),
            };

        }

        std::optional<LoadUpperImm> decode_aui_pc([[maybe_unused]] std::uint32_t instr) {
            std::uint32_t rd = fields::rd(instr);
            std::int32_t imm = fields::immU(instr);

            return LoadUpperImm {
                .rd = reg_from_uint32(rd),
                .add_pc = true,
                .imm = imm_from_int32(imm),
            };
        }

        std::optional<Store> decode_store([[maybe_unused]] std::uint32_t instr) {
            std::uint32_t rs1 = fields::rs1(instr);
            std::int32_t imm = fields::immS(instr);
            std::uint32_t rs2 = fields::rs2(instr);
            AccessSize access_size;
            switch (fields::funct3(instr)) {
                case 0: // sb
                    access_size = AccessSize::Byte;
                    break;
                case 1: // sh
                    access_size = AccessSize::Half;
                    break;
                case 2: // sw
                    access_size = AccessSize::Word;
                    break;
                default:
                    return std::nullopt;
            }
            return Store {
                .rs1 = rs1,
                .imm = static_cast<Immediate>(imm),
                .rs2 = rs2,
                .access_size = access_size
            };
        }

        std::optional<RegOp> decode_reg_op([[maybe_unused]] std::uint32_t instr) {
            std::uint32_t rs1 = fields::rs1(instr);
            std::uint32_t rs2 = fields::rs2(instr);
            std::uint32_t rd = fields::rd(instr);
            std::uint32_t funct3 = fields::funct3(instr);
            std::uint32_t funct7 = fields::funct7(instr);
            AluOp op;
            switch (funct3) {
                case 0: // add or sub
                    if (funct7 == 0x0) {
                        op = AluOp::Add;
                    } else if (funct7 == 0x20) {
                        op = AluOp::Sub;
                    } else {
                        return std::nullopt;
                    }
                    break;
                case 4: // xor
                    if (funct7 != 0x0) return std::nullopt;
                    op =  AluOp::Xor;
                    break;
                case 6: // or
                    if (funct7 != 0x0) return std::nullopt;
                    op = AluOp::Or;
                    break;
                case 7:
                    if (funct7 != 0x0) return std::nullopt;
                    op = AluOp::And;
                    break;
                case 1: // shift left logical
                    if (funct7 != 0x0) return std::nullopt;
                    op = AluOp::ShiftLeftLogical;
                    break;
                case 5: // shift right logical or right arith
                    if (funct7 == 0x0) {
                        op = AluOp::ShiftRightLogical;
                    } else if (funct7 == 0x20) {
                        op = AluOp::ShiftRightArith;
                    } else {
                        return std::nullopt;
                    }
                    break;
                case 2:
                    if (funct7 != 0x0) return std::nullopt;
                    op = AluOp::SetLessThan;
                    break;
                case 3:
                    if (funct7 != 0x0) return std::nullopt;
                    op = AluOp::SetLessThanU;
                    break;
                default:
                    return std::nullopt;
            }

            return RegOp {
                .op = op,
                .rs1 = rs1,
                .rs2 = rs2,
                .rd = rd
            };
        }

        std::optional<LoadUpperImm> decode_lui([[maybe_unused]] std::uint32_t instr) {
            std::uint32_t rd = fields::rd(instr);
            std::int32_t imm = fields::immU(instr);

            return LoadUpperImm {
                .rd = reg_from_uint32(rd),
                .add_pc = false,
                .imm = imm_from_int32(imm),
            };
        }

        std::optional<Branch> decode_branch(std::uint32_t instr) {
            std::int32_t imm = fields::immB(instr);
            std::uint32_t funct3 = fields::funct3(instr);
            std::uint32_t rs1 = fields::rs1(instr);
            std::uint32_t rs2 = fields::rs2(instr);
            BranchCond cond;
            Comparison mode;
            
            switch (funct3) {
                case 0: // beq
                    cond = BranchCond::Equal;
                    mode = Comparison::Unsigned;
                    break;
                case 1: // bne
                    cond = BranchCond::NotEqual;
                    mode = Comparison::Unsigned;
                    break;
                case 4: // blt
                    cond = BranchCond::LessThan;
                    mode = Comparison::Signed;
                    break;

                case 5: // bge
                    cond = BranchCond::GreaterOrEqual;
                    mode = Comparison::Signed;
                    break;

                case 6: // bltu
                    cond = BranchCond::LessThan;
                    mode = Comparison::Unsigned;
                    break;

                case 7: // bgeu
                    cond = BranchCond::GreaterOrEqual;
                    mode = Comparison::Unsigned;
                    break;
                default:
                    return std::nullopt;
            }
            return Branch {
                .cond = cond,
                .rs1 = reg_from_uint32(rs1),
                .rs2 = reg_from_uint32(rs2),
                .imm = imm_from_int32(imm),
                .mode = mode,
            };
        }

        std::optional<JumpLink> decode_jal([[maybe_unused]] std::uint32_t instr) {
            std::uint32_t rd = fields::rd(instr);
            std::int32_t imm = fields::immJ(instr);
            return JumpLink {
                .rd = reg_from_uint32(rd),
                .imm = imm_from_int32(imm)
            };
        }

        std::optional<JumpLinkRegister> decode_jalr([[maybe_unused]] std::uint32_t instr) {
            if (fields::funct3(instr) != 0) {
                return std::nullopt;
            }
            std::uint32_t rd = fields::rd(instr);
            std::uint32_t rs1 = fields::rs1(instr);
            std::int32_t imm = fields::immI(instr);

            return JumpLinkRegister {
                .rd = reg_from_uint32(rd),
                .rs1 = reg_from_uint32(rs1),
                .imm = imm_from_int32(imm),
            };

        }

        std::optional<System> decode_system([[maybe_unused]] std::uint32_t instr) {
            std::uint32_t funct7 = fields::immI(instr);
            if (fields::funct3(instr) != 0) {
                return std::nullopt;
            }
            switch (funct7) {
                case 0:
                    return System { SystemOp::Ecall };
                case 1:
                    return System { SystemOp::Ebreak };
                default:
                    return std::nullopt;
            }
        }
    } // namespace

    std::optional<Fence> decode_miscmem(std::uint32_t instr) {
        if (fields::funct3(instr) != 0) return std::nullopt;

        return Fence {};
    }

    // later we can add raw bits inside the illegals for debugging
    Instruction instr_from_opt(std::optional<Instruction> opt_instr) {
        return opt_instr == std::nullopt ? IllegalInstruction {} : *opt_instr;
    }

    Instruction decode(std::uint32_t instr) {
        using enum Opcode;
        // determine instruction type
        std::uint8_t raw_opcode = instr & ((1 << 7) - 1); // opcodes are 7 long
        Opcode opcode = static_cast<Opcode>(raw_opcode);
        switch (opcode) {
            case Load:
                return instr_from_opt(decode_load(instr));
            case MiscMem:
                return instr_from_opt(decode_miscmem(instr));
            case RegOpImm:
                return instr_from_opt(decode_reg_op_imm(instr));
            case Auipc:
                return instr_from_opt(decode_aui_pc(instr));
            case Store:
                return instr_from_opt(decode_store(instr));
            case RegOp:
                return instr_from_opt(decode_reg_op(instr));
            case Lui:
                return instr_from_opt(decode_lui(instr));
            case Branch:
                return instr_from_opt(decode_branch(instr));
            case Jalr:
                return instr_from_opt(decode_jalr(instr));
            case Jal:
                return instr_from_opt(decode_jal(instr));
            case System:
                return instr_from_opt(decode_system(instr));
        }

        return IllegalInstruction {};
    }
} // namespace sim