#include <cstdint>
#include "decode.h"
#include "instruction/instruction.h"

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


    Instruction decode(std::uint32_t instr) {

        // determine instruction type
        std::uint8_t raw_opcode = instr & (1 << 7); // opcodes are 7 long
        Opcode opcode = static_cast(raw_opcode);
        switch (opcode) {
            case Opcode::RegOpImm:
                std::cout << "we got the regopimm!" << std::endl;
                break;
            default:
                break;
        }

        // random weird default for now
        return Beq();
    }
} // namespace sim