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
    struct RegWrite {
        RegIndex reg;
        std::uint32_t value;
    };
    enum class Trap {
        Ecall,
        Ebreak,
        IllegalInstruction,
    };
    struct BranchOutcome {
        std::uint32_t target;
        bool taken;
    };

    struct Effect {
        std::optional<RegWrite> reg_write;
        std::optional<MemWrite> mem_write;      // {addr, size, value}
        std::optional<MemRead>  mem_read;       // the load's target register is filled in later
        std::optional<std::uint32_t> next_pc;   // branches and jumps
        std::optional<Trap> trap;
    };
    Effect effect_from(const Instruction& instr);
}