#include <variant>
#include <stdexcept>
#include "effect.h"
#include "instruction/instruction.h"
#include "register/register_file.h"
#include "util/overload.h"

namespace sim {
     /*
    std::string describe(const Instruction& inst) {
      return std::visit(overloaded{
          [](const Sw& _)   { return std::string("sw"); },
          [](const Lw& _)   { return std::string("lw"); },
          [](const Addi& _) { return std::string("addi"); },
          [](const Beq& _)  { return std::string("beq"); },
      }, inst);
    } */

    Effect from_reg_op_imm(const RegOpImm& reg_op_imm) {
        throw std::logic_error("from_reg_op_imm not yet implemented");
    }

    Effect from_reg_op(const RegOp& reg_op) {
        throw std::logic_error("from_reg_op not yet implemented");
    }

    Effect from_store(const Store& store) {
        throw std::logic_error("from_store not yet implemented");
    }

    Effect from_load(const Load& load) {
        throw std::logic_error("from_load not yet implemented");
    }

    Effect from_branch(const Branch& branch) {
        throw std::logic_error("from_branch not yet implemented");
    }

    Effect from_jump_link(const JumpLink& jump_link) {
        throw std::logic_error("from_jump_link not yet implemented");
    }

    Effect from_jump_link_register(const JumpLinkRegister& jump_link_register) {
        throw std::logic_error("from_jump_link_register not yet implemented");
    }

        Effect from_load_upper_imm(const LoadUpperImm& load_upper_imm) {
        throw std::logic_error("from_load_upper_imm not yet implemented");
    }

    Effect from_illegal_instruction(const IllegalInstruction& illegal_instruction) {
        throw std::logic_error("from_illegal_instruction not yet implemented");
    }

    Effect effect_from(const Instruction& instr) {
        return std::visit(overloaded{
            [](const RegOpImm& reg_op_imm)                 { return from_reg_op_imm(reg_op_imm); },
            [](const RegOp& reg_op)                        { return from_reg_op(reg_op); },
            [](const Store& store)                         { return from_store(store); },
            [](const Load& load)                           { return from_load(load); },
            [](const Branch& branch)                       { return from_branch(branch); },
            [](const JumpLink& jump_link)                  { return from_jump_link(jump_link); },
            [](const JumpLinkRegister& jump_link_register) { return from_jump_link_register(jump_link_register); },
            [](const LoadUpperImm& load_upper_imm)         { return from_load_upper_imm(load_upper_imm); },
            [](const IllegalInstruction& illegal_instruction) { return from_illegal_instruction(illegal_instruction); },
        }, instr);
    }
}