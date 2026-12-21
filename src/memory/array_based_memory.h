#pragma once

#include <array>
#include "memory/memory.h"
#include <span>
#include <algorithm>

namespace sim {
    class ArrayBasedMemory : public Memory {
      public:
        void Write(MemoryAddress loc, Word val, AccessSize size) override {
            size_t bytes = access_bytes(size);
            if (loc + bytes > mem_arr_.size()) {
                return;
            }

            for (size_t i = 0; i < bytes; i++) {
                std::uint32_t byte = (val >> (i * 8)) & 0xFF;
                mem_arr_[loc + i] = byte;
            }
        }

        std::optional<std::uint32_t> Read(MemoryAddress loc, AccessSize size) override {
            size_t bytes = access_bytes(size);
            if (loc + bytes > mem_arr_.size()) {
                return std::nullopt;
            }
            std::uint32_t result = 0;
            for (size_t i = 0; i < bytes; i++) {
                // byte is uint32_t so we can shift it safely
                std::uint32_t byte = static_cast<std::uint32_t>(mem_arr_[loc + i]);
                result = result | (byte << (i * 8));
            }

            return result;
        }

        std::vector<std::uint8_t> ReadRange(MemoryAddress start, size_t length) override {
            if (start + length > mem_arr_.size()) {
                throw std::invalid_argument("reading range reaches outside of memory");
            }
            std::vector<std::uint8_t> result;
            result.reserve(length);
            for (size_t i = 0; i < length; i++) {
                result.push_back(mem_arr_[start + i]);
            }
            return result;
        }

        void WriteRange(std::span<std::uint8_t> elems, MemoryAddress start) override {
            if (start + elems.size() > mem_arr_.size()) {
                throw std::invalid_argument("writing range reaches outside of memory");
            }
            std::copy(elems.begin(), elems.end(), mem_arr_.begin() + start);
        }

      private:
        std::array<std::uint8_t, 4096> mem_arr_{};
    };
} // namespace sim