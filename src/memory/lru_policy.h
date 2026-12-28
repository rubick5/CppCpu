#pragma once
#include "memory/memory.h"
#include "memory/replacement_policy.h"

namespace sim {
    class LruPolicy : public ReplacementPolicy {
      public:
        explicit LruPolicy(size_t sets, size_t ways) : ways_(ways),
            state_(sets, std::vector<std::uint64_t>(ways, 0)) {}
        size_t ChooseVictim(size_t set) override {
            size_t smallest_index = 0;
            std::uint64_t smallest_clock = state_[set][0];
            for (size_t i = 1; i < ways_; i++) {
                std::uint64_t c = state_[set][i];
                if (c < smallest_clock) {
                    smallest_index = i;
                    smallest_clock = c;
                }
            }
            return smallest_index;
        }
       
        // for lru these are the same but for other policies maybe not
        void OnHit(size_t set, size_t way) override {
            state_[set][way] = clock_++;
        }
        void OnInsert(size_t set, size_t way) override {
            state_[set][way] = clock_++;
        }

      private:
        size_t ways_;
        std::uint64_t clock_ = 0;
        std::vector<std::vector<std::uint64_t>> state_;
    };
}