#pragma once

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include "memory/memory.h"
#include "branch_predictor/branch_predictor.h"

namespace sim {
    class BimodalPredictor : public BranchPredictor {
      public:
        explicit BimodalPredictor(size_t size) : state_(size, 1) {}

        bool Predict(MemoryAddress pc) {
            size_t index = (pc >> 2) % state_.size();
            return state_[index] > 1;
        }
        void Update(MemoryAddress pc, bool taken) {
            size_t index = (pc >> 2) % state_.size();
            std::uint8_t new_value = taken ?
                std::min(state_[index] + 1, 3) :
                std::max(state_[index] - 1, 0);
            state_[index] = new_value;
        }
      private:
        std::vector<std::uint8_t> state_;
    };
}