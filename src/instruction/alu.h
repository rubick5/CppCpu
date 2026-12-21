#include "register/register_file.h"


namespace sim {
    enum class AluOp {
        Add, Sub, Xor, Or, And,
        ShiftLeftLogical, ShiftRightLogical, ShiftRightArith,
        SetLessThan, SetLessThanU,
    };
}

namespace sim::alu {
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
            case AluOp::ShiftLeftLogical:
                return operand1 << operand2;
            case AluOp::ShiftRightLogical:
                return operand1 >> operand2;
            case AluOp::ShiftRightArith: {
                std::int32_t x = static_cast<std::int32_t>(operand1);
                std::uint32_t shamt = operand2 & 01F;
                std::int32_t result = x >> shamt;
                return reg_from_uint32(static_cast<uint32_t>(result));
            }
        }
    }
}