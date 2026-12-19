#pragma once
#include <cstdint>
#include "instruction/instruction.h"

namespace sim {
    Instruction decode(std::uint32_t instr);
}