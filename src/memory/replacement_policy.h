#pragma once

#include <cstddef>

namespace sim {
    class ReplacementPolicy {
      public:
        virtual ~ReplacementPolicy() = default;
        virtual size_t ChooseVictim(size_t set) = 0;
        virtual void OnHit(size_t set, size_t way) = 0;
        virtual void OnInsert(size_t set, size_t way) = 0;
    };
}