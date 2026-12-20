#pragma once

#include <variant>
#include <optional>
#include <utility>
#include "register/register_file.h"
#include "instruction/instruction.h"
#include "memory/memory.h"

namespace sim {
    struct MemWrite {
        MemoryAddress addr;
        size_t size;
        std::uint64_t value;
    };
    struct MemRead {
        MemoryAddress addr;
        RegIndex r;
    };
    struct Effect {
        std::optional<std::pair<RegIndex, std::uint32_t>> reg_write;
        std::optional<MemWrite> mem_write;      // {addr, size, value}
        std::optional<MemRead>  mem_read;       // the load's target register is filled in later
        std::optional<std::uint32_t> next_pc;   // branches and jumps
    };
    Effect effect_from(const Instruction instr);
}