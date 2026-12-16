#pragma once

#include <cstdint>
#include <variant>
#include "util/overload.h"
#include "cpu/register_file.h"


struct ExecutionCtx {
    RegisterFile& regs;
    MemoryDevice& mem;
    std::uint32_t& pc;
};


namespace sim {
    class Sw {};
    class Lw {};
    class Addi {};
    class Beq {};
    using Instruction = std::variant<Sw, Lw, Addi, Beq /*, ... */>;
}