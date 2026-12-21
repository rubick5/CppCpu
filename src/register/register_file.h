#pragma once
#include <cstddef>
#include <cstdint>
#include <cassert>

namespace sim {
    constexpr std::size_t kNumRegisters = 32;
    using RegIndex = size_t;
    using RegisterValue = std::uint32_t;

    constexpr RegIndex kRegA7 = 17;
    constexpr RegIndex kRegA0 = 10;


    constexpr RegIndex reg_from_uint32(std::uint32_t raw) {
        assert(raw < 32);
        return static_cast<RegIndex>(raw);
    }
    class RegisterFile {
      public:
        virtual ~RegisterFile() = default;

        virtual void Write(RegIndex reg_index, RegisterValue val) = 0;
        virtual RegisterValue Read(RegIndex reg_index) const = 0;
    };

}