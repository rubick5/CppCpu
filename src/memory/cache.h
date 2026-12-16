#pragma once

#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include "memory/memory.h"
#include "util/map_util.h"

namespace sim {

    class Cache {
      public:
        explicit Cache(size_t ways, size_t set_count) : ways_(ways), set_count_(set_count) {
            // index mask will be the first number of bits,
            tag_mask_ = (std::uint64_t{1} << (ways_ + 1)) - 1;
            index_mask_ = ~tag_mask_;
        }


        std::optional<size_t> GetLine(MemoryAddress address) {
            // split the address into index and tag:
            std::uint64_t index = address;
            std::uint64_t tag = address;
            std::optional<std::unordered_map<std::uint64_t, std::uint64_t>>
                set = lookup(sets_, index);
            if (set == std::nullopt) return std::nullopt;
            return lookup(*set, tag);
        }

      private:
        std::unordered_map<std::uint64_t, std::unordered_map<std::uint64_t, std::uint64_t>> sets_;
        std::uint64_t ways_;
        std::uint64_t set_count_;
        std::uint64_t tag_mask_;
        std::uint64_t index_mask_;
    };
} // namespace sim