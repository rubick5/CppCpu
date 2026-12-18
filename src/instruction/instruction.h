#pragma once

#include <cstdint>
#include <variant>
#include "util/overload.h"
#include "memory/memory.h"
#include "instruction/effect.h"
#include "register/register_file.h"

namespace sim {
    struct ExecutionCtx {
        RegisterFile& regs;
        Memory& mem;
        std::uint32_t& pc;
    };


    class Sw {};
    class Lw {};
    class Addi {};
    class Beq {};
    using Instruction = std::variant<Sw, Lw, Addi, Beq /*, ... */>;

    Effect get_effect(const Instruction& instr);
}