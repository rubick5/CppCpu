#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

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
        }

      private:
        size_t ways_;
        size_t sets_;
        size_t line_bytes_;
        std::vector<std::vector<Line>> state_;
    };
}