#pragma once

#include <cstdint>
#include <cstddef>
#include <unordered_map>
#include "memory/memory.h"
#include "instruction/instruction.h"
#include "register/register_file.h"

using LogicalRegister = size_t;

namespace sim {
    class Cpu {
      public:
        Cpu();
        explicit Cpu(std::unique_ptr<Memory> mem);
        void Cycle();

      private:
        std::unique_ptr<Memory> memory_;
        MemoryAddress pc_;
        RegisterFile register_file_;
        std::uint64_t Fetch();
        void Execute();
    };

} // namespace sim