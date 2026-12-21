#pragma once

#include "register/register_file.h"


namespace sim {
    enum class AluOp {
        Add, Sub, Xor, Or, And,
        ShiftLeftLogical, ShiftRightLogical, ShiftRightArith,
        SetLessThan, SetLessThanU,
    };
}

namespace sim::alu {
    constexpr std::uint32_t kShamtMask = 0x1F;
    constexpr RegisterValue eval(
        AluOp op, RegisterValue operand1, RegisterValue operand2
    ){
        switch (op) {
            case AluOp::Add:
                return operand1 + operand2; // 2's complement means we don't care about sign
            case AluOp::Sub:
                return operand1 - operand2;
            case AluOp::Xor:
                return operand1 ^ operand2;
            case AluOp::Or:
                return operand1 | operand2;
            case AluOp::And:
                return operand1 & operand2;
            case AluOp::ShiftLeftLogical: {
                std::uint32_t shamt = operand2 & kShamtMask;
                return operand1 << shamt;
            }
            case AluOp::ShiftRightLogical: {
                std::uint32_t shamt = operand2 & kShamtMask;
                return operand1 >> shamt;
            }
            case AluOp::ShiftRightArith: {
                std::int32_t x = static_cast<std::int32_t>(operand1);
                std::uint32_t shamt = operand2 & kShamtMask;
                std::int32_t result = x >> shamt;
                return static_cast<RegisterValue>(result);
            }
            case AluOp::SetLessThan: {
                std::int32_t s1 = static_cast<std::int32_t>(operand1);
                std::int32_t s2 = static_cast<std::int32_t>(operand2);
                return (s1 < s2) ? 1 : 0;
            }
            case AluOp::SetLessThanU:
                return (operand1 < operand2) ? 1 : 0;
        }
    }
}