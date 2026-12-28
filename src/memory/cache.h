#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include "memory/replacement_policy.h"
#include "memory/memory.h"

namespace sim {
    struct EvictedLine {
        std::vector<std::uint8_t> data;
        MemoryAddress addr;
    };
    struct CacheConfig {
        size_t ways;
        size_t sets;
        size_t line_bytes;
    };
    struct Line {
        bool valid = false;
        bool dirty = false;
        std::uint32_t tag = 0;
        std::vector<std::uint8_t> data;
    };

    class Cache {
      public:
        explicit Cache(CacheConfig conf, std::unique_ptr<ReplacementPolicy> policy)
            : ways_(conf.ways), sets_(conf.sets), line_bytes_(conf.line_bytes),
            state_(conf.sets, std::vector<Line>(conf.ways, Line {})),
            replacement_policy_(std::move(policy))
        {
            index_mask_ = (sets_ - 1) * line_bytes_;
            tag_mask_ = ~(sets_ * line_bytes_ - 1);
            offset_mask_ = line_bytes_ - 1;
        }

        std::optional<std::vector<std::uint8_t>> Access(MemoryAddress addr, AccessSize size);
        std::optional<EvictedLine> StoreLine(MemoryAddress addr, std::vector<std::uint8_t> bytes);

      private:
        size_t ways_;
        size_t sets_;
        size_t line_bytes_;
        std::vector<std::vector<Line>> state_;

        std::uint32_t index_mask_;
        std::uint32_t tag_mask_;
        std::uint32_t offset_mask_;

        std::unique_ptr<ReplacementPolicy> replacement_policy_;
    };
}