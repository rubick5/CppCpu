#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include "util/map_util.h"

using MemoryAddress = std::uint64_t;

namespace sim {

    class Memory {
      public:
        virtual ~Memory() = default;

        virtual void Write(MemoryAddress loc, std::uint64_t val) = 0;
        virtual std::optional<std::uint64_t> Read(MemoryAddress loc) = 0;
    };
} // namespace sim