#include "decode.h"
#include "instruction/instruction.h"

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