#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include "memory/memory.h"

namespace sim {
    struct CacheConfig {
        size_t ways;
        size_t sets;
        size_t line_bytes;
    };
    struct Line {
        bool valid = false;
        bool dirty = false;
        std::uint32_t tag = 0;
        std::uint64_t last_used = 0;
    };
    class Cache {
      public:
        explicit Cache(CacheConfig conf) {
            ways_ = conf.ways;
            sets_ = conf.sets;
            line_bytes_ = conf.line_bytes;
            for (size_t i = 0; i < sets_; i++) {
                state_.emplace_back(ways_, Line {});
            }
            index_mask_ = (sets_ - 1) * line_bytes_;
            tag_mask_ = ~(sets_ * line_bytes_ - 1);
            offset_mask_ = line_bytes_ - 1;
        }

        bool Access(MemoryAddress addr, AccessSize size);

      private:
        size_t ways_;
        size_t sets_;
        size_t line_bytes_;
        std::vector<std::vector<Line>> state_;

        std::uint32_t index_mask_;
        std::uint32_t tag_mask_;
        std::uint32_t offset_mask_;
    };
}