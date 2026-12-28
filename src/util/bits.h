#pragma once
#include <cstdint>
#include <cassert>
#include <vector>

namespace sim::bits {
    inline std::uint32_t bytes_to_val(const std::vector<std::uint8_t>& bytes) {
        assert(bytes.size() <= 4);
        std::uint32_t result = 0;
        std::uint32_t shamt = 0;
        for (size_t i = 0; i < bytes.size(); i++) {
            result += bytes[i] << shamt;
            shamt += 8;
        }
        return result;
    }

    inline std::vector<std::uint8_t> extract_bytes(std::uint32_t val, size_t bytes) {
        std::vector<std::uint8_t> result;
        std::uint32_t mask = 0xFF; // masks top byte
        for (size_t i = 0; i < bytes; i++) {
            result.push_back(val & mask);
            val = val >> 8;
        }
        return result;
    }
    /* Note: upper and lower are inclusive to match the spec */
    constexpr std::uint32_t extract_bits(std::uint32_t x, unsigned upper, unsigned lower) {
        assert(lower <= upper);
        assert(upper < 32 && lower >= 0);
        const unsigned width = upper - lower + 1;
        return (x >> lower) & (~std::uint32_t{0} >> (32 - width));
    }

    constexpr std::int32_t sign_extend(std::uint32_t x, unsigned width) {
        assert(width <= 32 && width >= 1);
        const unsigned shift = 32 - width;
        // shift it all the way left, convert to int32_t,
        // then shift back and c++ will keep the right value
        // for us
        return static_cast<std::int32_t>(x << shift) >> shift;
    }

    static_assert(extract_bits(0x007302B3, 6, 0)   == 0b0110011);   // opcode of add x5, x6, x7
    static_assert(extract_bits(0x007302B3, 11, 7)  == 5);           // rd
    static_assert(extract_bits(0xFFFFFFFF, 31, 0)  == 0xFFFFFFFF);  // full width works
    static_assert(sign_extend(0xFFF, 12) == -1);
    static_assert(sign_extend(0x7FF, 12) == 2047);


} // namespace sim::bits