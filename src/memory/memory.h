#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include "util/map_util.h"


namespace sim {
    using MemoryAddress = std::uint32_t;

    class Memory {
      public:
        virtual ~Memory() = default;

        virtual void Write(MemoryAddress loc, std::uint32_t val) = 0;
        virtual std::optional<std::uint32_t> Read(MemoryAddress loc) = 0;
    };
} // namespace sim