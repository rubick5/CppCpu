#pragma once

#include <cstdint>
#include <variant>
#include "util/overload.h"
#include "memory/memory.h"
#include "instruction/effect.h"
#include "register/register_file.h"

namespace sim {
    typedef std::int32_t Immediate;
    struct ExecutionCtx {
        RegisterFile& regs;
        Memory& mem;
        std::uint32_t& pc;
    };


    class Sw {};
    class Lw {};
    struct Addi {
        RegIndex src;
        RegIndex dest;
        Immediate imm;
    };
    class Beq {};
    using Instruction = std::variant<Sw, Lw, Addi, Beq /*, ... */>;

    Effect get_effect(const Instruction& instr);
}