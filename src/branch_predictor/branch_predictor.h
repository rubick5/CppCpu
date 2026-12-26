#pragma once

#include "memory/memory.h"

namespace sim {
    class BranchPredictor {
      public:
        virtual ~BranchPredictor() = default;
        virtual bool Predict(MemoryAddress pc) = 0;
        virtual void Update(MemoryAddress pc, bool taken) = 0;
    };
}