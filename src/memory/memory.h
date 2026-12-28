#pragma once

#include "util/map_util.h"
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <span>
#include <vector>


namespace sim {
    using Word = std::uint32_t;
    using MemoryAddress = Word;

    enum class AccessSize : std::uint8_t {
        Byte = 1,
        Half = 2,
        Word = 4,
    };

    constexpr size_t access_bytes(AccessSize a) {
        return static_cast<size_t>(a);
    }

    class Memory {
      public:
        virtual ~Memory() = default;

        virtual bool Write(MemoryAddress loc, std::uint32_t val, AccessSize size) = 0;
        virtual std::optional<std::uint32_t> Read(MemoryAddress loc, AccessSize size) = 0;
        virtual std::vector<std::uint8_t> ReadRange(MemoryAddress start, size_t length) = 0;
        virtual void WriteRange(std::span<std::uint8_t> elems, MemoryAddress start) = 0;


        virtual std::vector<std::uint8_t> ReadLine(MemoryAddress start, size_t length) = 0;
        virtual void WriteLine(std::span<std::uint8_t> elems, MemoryAddress start) = 0;
    };
} // namespace sim