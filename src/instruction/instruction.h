#pragma once

#include <cstdint>
#include <variant>
#include "util/overload.h"
#include "memory/memory.h"
#include "register/register_file.h"
#include "instruction/alu.h"

namespace sim {
    typedef std::int32_t Immediate;
    constexpr Immediate imm_from_int32(std::int32_t imm) {
        return imm;
    }

    constexpr size_t kImmWidthIType = 12;

    enum class BranchCond {
        Equal,
        NotEqual,
        LessThan,
        GreaterOrEqual,
    };
    enum class Comparison {
        Signed,
        Unsigned,
    };
    struct RegOpImm {
        AluOp op;
        RegIndex rs1;
        RegIndex rd;
        Immediate imm;
    };
    struct RegOp {
        AluOp op;
        RegIndex rs1;
        RegIndex rs2;
        RegIndex rd;
    };
    struct Store {
        RegIndex rs1;           // base address register
        Immediate imm;          // offset from rs1
        RegIndex rs2;           // register holding the value to store
        AccessSize access_size;
    };
    struct Load {
        RegIndex rd;
        RegIndex rs1;
        Immediate imm;
        AccessSize access_size;
        bool zero_extend;
    };
    struct Branch {
        BranchCond cond;
        RegIndex rs1;
        RegIndex rs2;
        // we don't separately consider the signed-ness of this offset in-struct,
        // we can set it to pos or neg while building the instruction
        Immediate imm;
        Comparison mode;
    };
    struct JumpLink {
        RegIndex rd;
        Immediate imm;
    };
    struct JumpLinkRegister {
        RegIndex rd;
        RegIndex rs1;
        Immediate imm;
    };
    struct LoadUpperImm {
        RegIndex rd;
        bool add_pc;
        Immediate imm;
    };

    enum class SystemOp {
        Ecall, Ebreak,
    };

    struct System { SystemOp op; };

    struct Fence {};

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
        System,
        Fence,
        IllegalInstruction
    >;
} // namespace sim