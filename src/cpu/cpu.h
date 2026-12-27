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
#include "branch_predictor/branch_predictor.h"
#include "branch_predictor/constant_predictor.h"

namespace sim {
    constexpr std::uint32_t kExitValue = 93;

    enum class StopReason {
        Exit,
        Breakpoint,
        Illegal,
    };
    class Cpu {
      public:
        explicit Cpu(
            std::unique_ptr<Memory> mem = std::make_unique<ArrayBasedMemory>(),
            std::unique_ptr<BranchPredictor> bp = std::make_unique<ConstantPredictor>(true)
        );
        RegisterValue exit_code() const { return exit_code_; }
        std::uint64_t instrs_committed() const { return instrs_committed_; }
        std::uint64_t misprediction_count() const { return misprediction_count_; }
        StopReason GetStopReason() const { return stop_reason_; }
        bool terminated() const { return terminated_; }
        void Cycle(bool logging = false);
        void Run(bool logging = false) {
            while (!terminated_) {
                Cycle(logging);
            }
        }
        void CommitEffect(Effect e);

        Memory& memory() const [[clang::lifetimebound]] { return *memory_; }
        RegisterFile& register_file() const [[clang::lifetimebound]] { return *register_file_; }

      private:
        std::unique_ptr<Memory> memory_;
        std::unique_ptr<BranchPredictor> branch_predictor_;
        std::uint64_t instrs_committed_ = 0;
        std::uint64_t misprediction_count_ = 0;
        MemoryAddress pc_;
        std::unique_ptr<RegisterFile> register_file_;
        bool terminated_ = false;
        RegisterValue exit_code_;
        StopReason stop_reason_;
        std::uint32_t Fetch() const;
        void Execute();
        void Terminate(StopReason stop_reason);
        void LogStatus() const;
        void HandleEcall();
        EffectContext GetEffectContext(Instruction instr);
    };

} // namespace sim