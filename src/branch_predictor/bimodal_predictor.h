#pragma once

#include <cstddef>
#include <cstdint>
#include "memory/memory.h"
#include "branch_predictor/branch_predictor.h"

namespace sim {
    class BimodalPredictor : public BranchPredictor {
      public:
        explicit BimodalPredictor(size_t size) : state_(size, 1) {}

        bool Predict(MemoryAddress pc) {
            size_t index = pc >> 2 % state_.size();
            return state_[index] < 2;
        }
        void Update(MemoryAddress pc, bool taken) {
            size_t index = pc >> 2 % state_.size();
            state_[index] = (state_[index] + 1) % 4;
        }
      private:
        std::vector<std::uint8_t> state_;
    };
}