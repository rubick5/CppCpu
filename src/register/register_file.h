#pragma once
#include <cstddef>
#include <cstdint>
#include <cassert>

namespace sim {
    typedef size_t RegIndex;
    constexpr RegIndex reg_from_uint32(std::uint32_t raw) {
        assert(raw < 32);
        return static_cast<RegIndex>(raw);
    }
    class RegisterFile {};

}