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

    class ArrayBasedMemory : public Memory {
      public:
        void Write(MemoryAddress loc, std::uint64_t val) override {
            if (loc >= mem_arr_.size()) {
                return;
            }
            mem_arr_[loc] = val;
        }

        std::optional<std::uint64_t> Read(MemoryAddress loc) override {
            if (loc >= mem_arr_.size()) {
                return std::nullopt;
            }
            return mem_arr_[loc];
        }

      private:
        std::array<std::optional<std::uint64_t>, 2048> mem_arr_;

    };
} // namespace sim