#pragma once

#include "branch_predictor/branch_predictor.h"

namespace sim {
    class ConstantPredictor : public BranchPredictor {
      public:
        explicit ConstantPredictor(bool setting) : setting_(setting) {}
        bool Predict([[maybe_unused]] MemoryAddress pc) override {
            return setting_;
        }
        void Update([[maybe_unused]] MemoryAddress pc, [[maybe_unused]] bool taken) override {}
      private:
        bool setting_;
    };
}