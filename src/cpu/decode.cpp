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
    Instruction decode(std::uint64_t instr) {
        // for now we just exit on illegal instruction
        switch(instr) {
            case 1:
                return Sw();
            case 2:
                return Lw();
            case 3:
                return Addi();
            case 4:
                return Beq();
        };
    }
} // namespace sim