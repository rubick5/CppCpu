#pragma once
#include "register/register_file.h"
#include <array>
#include <stdexcept>

namespace sim {
    class ArrayRegisterFile : public RegisterFile {
      public:
        ArrayRegisterFile() {}
        void Write(RegIndex reg_index, RegisterValue reg_value) override {
            if (reg_index >= kNumRegisters) {
                throw std::invalid_argument("invalid register write index");
            }
            if (reg_index != 0) { // we don't write to r0
                registers_[reg_index] = reg_value;
            }
        }
        RegisterValue Read(RegIndex reg_index) const override {
            if (reg_index >= kNumRegisters) {
                throw std::invalid_argument("invalid register read index");
            }
            return registers_[reg_index];
        }
      private:
        std::array<RegisterValue, kNumRegisters> registers_{};
    };
} // namespace sim