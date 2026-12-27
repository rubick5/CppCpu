#pragma once

#include "memory/memory.h"


namespace sim {
    class CachedMemory : public Memory {
      public:
        bool Write(MemoryAddress loc, std::uint32_t val, AccessSize size) override {
            return false;
        }
        std::optional<std::uint32_t> Read(MemoryAddress loc, AccessSize size) override {
            return std::nullopt;
        }
        std::vector<std::uint8_t> ReadRange(MemoryAddress start, size_t length) override {
            std::vector<std::uint8_t> placeholder;
            return placeholder;
        }
        void WriteRange(std::span<std::uint8_t> elems, MemoryAddress start) override {

        }

      private:
        std::unique_ptr<Memory> next_;
    };
}