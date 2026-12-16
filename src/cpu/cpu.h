#pragma once

#include <cstdint>
#include <cstddef>
#include <unordered_map>
#include "memory/memory.h"
#include "instruction/instruction.h"

using LogicalRegister = size_t;

namespace sim {
    class Cpu {
      public:
        Cpu() {}



      private:
        std::unique_ptr<Memory> memory_;
        MemoryAddress pc_;
        std::uint64_t Fetch();
        Instruction Decode();
        void Execute();
    };

} // namespace sim