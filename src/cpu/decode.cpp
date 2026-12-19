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
        Load    = 0b0000011,  // lb, lh, lw, lbu, lhu           (I-type)
        MiscMem = 0b0001111,  // fence                          (FENCE)
        RegOpImm   = 0b0010011,  // addi, xori, ori, andi, slli, srli, srai, slti, sltiu  (I-type)
        Auipc   = 0b0010111,  // auipc                          (U-type)
        Store   = 0b0100011,  // sb, sh, sw                     (S-type)
        RegOp      = 0b0110011,  // add, sub, xor, or, and, sll, srl, sra, slt, sltu  (R-type)
        Lui     = 0b0110111,  // lui                            (U-type)
        Branch  = 0b1100011,  // beq, bne, blt, bge, bltu, bgeu (B-type)
        Jalr    = 0b1100111,  // jalr                           (I-type)
        Jal     = 0b1101111,  // jal                            (J-type)
        System  = 0b1110011,  // ecall, ebreak                  (I-type)
    };

    // Per-opcode decoders, called from decode() below. Internal to this file.
    // STUBS: each throws until it's implemented.
    namespace {
        std::optional<Load> decode_load(std::uint32_t instr) {
            std::uint32_t rd = bits::extract_bits(instr, 11, 7);
            std::uint32_t funct3 = bits::extract_bits(instr, 14, 12);
            std::uint32_t rs1 = bits::extract_bits(instr, 19, 15);
            std::int32_t imm = bits::sign_extend(bits::extract_bits(instr, 31, 20), 12);

            std::uint8_t byte_count;
            bool zero_extend = false;

            switch (funct3) {
                case 0: // load byte
                    byte_count = 1;
                    break;
                case 1: // load half
                    byte_count = 2;
                    break;
                case 2: // load word
                    byte_count = 4;
                    break;
                case 4: // load byte (unsigned)
                    byte_count = 1;
                    zero_extend = true;
                    break;
                case 5: // load half (unsigned)
                    byte_count = 2;
                    zero_extend = true;
                    break;
                default:
                    return std::nullopt;
            }

            return Load {
                .dest = reg_from_uint32(rd),
                .src = reg_from_uint32(rs1),
                .src_offset = imm_from_int32(imm),
                .byte_count = byte_count,
                .zero_extend = zero_extend,
            };
        }

        Instruction decode_miscmem([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_miscmem: not implemented");
        }

        Instruction decode_reg_op_imm([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_reg_op_imm: not implemented");
        }

        Instruction decode_aui_pc([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_aui_pc: not implemented");
        }

        Instruction decode_store([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_store: not implemented");
        }

        Instruction decode_reg_op([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_reg_op: not implemented");
        }

        Instruction decode_lui([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_lui: not implemented");
        }

        Instruction decode_branch([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_branch: not implemented");
        }

        Instruction decode_jalr([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_jalr: not implemented");
        }

        Instruction decode_jal([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_jal: not implemented");
        }

        Instruction decode_system([[maybe_unused]] std::uint32_t instr) {
            throw std::logic_error("decode_system: not implemented");
        }
    } // namespace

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

        throw std::logic_error("invalid instruction supplied");
    }
} // namespace sim