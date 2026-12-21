#pragma once

#include <variant>
#include <optional>
#include <utility>
#include <cstdint>
#include <iostream>
#include "register/register_file.h"
#include "instruction/instruction.h"
#include "memory/memory.h"

namespace sim {

    enum class Extend {
        Zero,
        Sign
    };

    struct MemWrite {
        MemoryAddress addr;
        std::uint32_t value; // RegisterValue? Word?
        AccessSize access_size;
    };
    struct MemRead {
        MemoryAddress addr;
        RegIndex dest;
        AccessSize access_size;
        Extend extend;
    };
    struct RegWrite {
        RegIndex reg;
        RegisterValue value;
    };
    enum class Trap {
        Ecall,
        Ebreak,
        IllegalInstruction,
    };
    struct BranchOutcome {
        MemoryAddress target;
        bool taken;
    };

    struct Effect {
        std::optional<RegWrite> reg_write;
        std::optional<MemWrite> mem_write;      // {addr, size, value}
        std::optional<MemRead>  mem_read;       // the load's target register is filled in later
        std::optional<BranchOutcome> branch_outcome;
        std::optional<Trap> trap;
    };

    struct EffectContext {
        std::optional<RegisterValue> rs1;
        std::optional<RegisterValue> rs2;
        MemoryAddress pc;
    };
    Effect effect_from(const Instruction& instr, EffectContext ctx);

    // Prints every field of an effect, one per line; NONE for an empty one.
    // Values are shown as hex, then signed decimal in brackets.
    // inline: it's defined in a header, so every .cpp that includes this
    // would otherwise get its own copy and the link would fail.
    inline void log_effect(const Effect& effect) {
        auto hex = [](std::uint32_t v) {
            std::cout << "0x" << std::hex << v << std::dec;
        };

        std::cout << "reg_write: ";
        if (effect.reg_write) {
            std::cout << "x" << static_cast<unsigned>(effect.reg_write->reg) << " = ";
            hex(effect.reg_write->value);
            std::cout << " (" << static_cast<std::int32_t>(effect.reg_write->value) << ")";
        } else {
            std::cout << "NONE";
        }
        std::cout << "\n";

        std::cout << "mem_write: ";
        if (effect.mem_write) {
            std::cout << "addr = ";
            hex(effect.mem_write->addr);
            std::cout << ", value = ";
            hex(effect.mem_write->value);
            std::cout << " (" << static_cast<std::int32_t>(effect.mem_write->value) << ")"
                      // uint8_t would print as a character, so widen it first
                      << ", size = " << static_cast<unsigned>(effect.mem_write->access_size) << " bytes";
        } else {
            std::cout << "NONE";
        }
        std::cout << "\n";

        std::cout << "mem_read: ";
        if (effect.mem_read) {
            std::cout << "addr = ";
            hex(effect.mem_read->addr);
            std::cout << ", dest = x" << static_cast<unsigned>(effect.mem_read->dest);
        } else {
            std::cout << "NONE";
        }
        std::cout << "\n";

        std::cout << "branch_outcome: ";
        if (effect.branch_outcome) {
            std::cout << (effect.branch_outcome->taken ? "taken" : "not taken") << ", target = ";
            hex(effect.branch_outcome->target);
        } else {
            std::cout << "NONE";
        }
        std::cout << "\n";

        std::cout << "trap: ";
        if (effect.trap) {
            switch (*effect.trap) {
                case Trap::Ecall:              std::cout << "Ecall"; break;
                case Trap::Ebreak:             std::cout << "Ebreak"; break;
                case Trap::IllegalInstruction: std::cout << "IllegalInstruction"; break;
            }
        } else {
            std::cout << "NONE";
        }
        std::cout << std::endl;
    }
}