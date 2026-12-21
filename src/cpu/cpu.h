#pragma once

#include <cstdint>
#include <memory>
#include <cstddef>
#include <unordered_map>
#include "memory/memory.h"
#include "memory/array_based_memory.h"
#include "instruction/effect.h"
#include "instruction/instruction.h"
#include "register/register_file.h"

namespace sim {
    class Cpu {
      public:
        Cpu();
        explicit Cpu(std::unique_ptr<Memory> mem);
        void Cycle(bool logging = false);
        void CommitEffect(Effect e);

        const Memory& memory() const [[clang::lifetimebound]] { return *memory_; }
        const RegisterFile& register_file() const [[clang::lifetimebound]] { return *register_file_; }

      private:
        std::unique_ptr<Memory> memory_;
        MemoryAddress pc_;
        std::unique_ptr<RegisterFile> register_file_;
        std::uint32_t Fetch() const;
        void Execute();
        void LogStatus();
        EffectContext GetEffectContext(Instruction instr);
    };

} // namespace sim