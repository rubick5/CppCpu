#pragma once

#include <cstddef>

namespace sim {
    class ReplacementPolicy {
      public:
        size_t ChooseVictim(size_t set);
    };
}