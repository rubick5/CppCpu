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
    constexpr std::uint32_t kExitValue = 93;
    class Cpu {
      public:
        Cpu();
        explicit Cpu(std::unique_ptr<Memory> mem);
        RegisterValue exit_code() { return exit_code_; }
        bool terminated() { return terminated_; }
        void Cycle(bool logging = false);
        void Run(bool logging = false) {
            while (!terminated_) {
                Cycle(logging);
            }
        }
        void CommitEffect(Effect e);

        const Memory& memory() const [[clang::lifetimebound]] { return *memory_; }
        const RegisterFile& register_file() const [[clang::lifetimebound]] { return *register_file_; }

      private:
        std::unique_ptr<Memory> memory_;
        MemoryAddress pc_;
        std::unique_ptr<RegisterFile> register_file_;
        bool terminated_ = false;
        RegisterValue exit_code_;
        std::uint32_t Fetch() const;
        void Execute();
        void Terminate();
        void LogStatus();
        void HandleEcall();
        EffectContext GetEffectContext(Instruction instr);
    };

} // namespace sim