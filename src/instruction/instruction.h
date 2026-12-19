#pragma once

#include <cstdint>
#include <variant>
#include "util/overload.h"
#include "memory/memory.h"
#include "instruction/effect.h"
#include "register/register_file.h"

namespace sim {
    typedef std::int32_t Immediate;
    constexpr Immediate imm_from_int32(std::int32_t imm) {
        return imm;
    }

    struct ExecutionCtx {
        RegisterFile& regs;
        Memory& mem;
        std::uint32_t& pc;
    };


    enum class AluOp {
        Add, Sub, Xor, Or, And,
        ShiftLeftLogical, ShiftRightLogical, ShiftRightArith,
        SetLessThan, SetLessThanU,
    };
    enum class BranchCond {
        Equal,
        NotEqual,
        LessThan,
        GreaterOrEqual,
    };
    struct RegOpImm {
        AluOp op;
        RegIndex src;
        RegIndex dest;
        Immediate imm;
    };
    struct RegOp {
        AluOp op;
        RegIndex r1;
        RegIndex r2;
        RegIndex dest;
    };
    struct Store {
        RegIndex dest;
        Immediate dest_offset;
        RegIndex src;
        std::uint8_t byte_count;
    };
    struct Load {
        RegIndex dest;
        RegIndex src;
        Immediate src_offset;
        std::uint8_t byte_count;
        bool zero_extend;
    };
    struct Branch {
        BranchCond cond;
        RegIndex r1;
        RegIndex r2;
        // we don't separately consider the signed-ness of this offset in-struct,
        // we can set it to pos or neg while building the instruction
        Immediate pc_offset;
    };
    struct JumpLink {
        RegIndex dest;
        Immediate pc_offset;
    };
    struct JumpLinkRegister {
        RegIndex dest;
        RegIndex src;
        Immediate src_offset;
    };
    struct LoadUpperImm {
        RegIndex dest;
        bool add_pc;
        Immediate imm;
    };

    struct IllegalInstruction {};

    using Instruction = std::variant<
        RegOpImm,
        RegOp,
        Store,
        Load,
        Branch,
        JumpLink,
        JumpLinkRegister,
        LoadUpperImm,
        IllegalInstruction
    >;

    Effect get_effect(const Instruction& instr);
}