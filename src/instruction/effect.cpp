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
    namespace {
        Effect from_reg_op_imm(const RegOpImm& reg_op_imm, EffectContext ctx) {
            throw std::logic_error("from_reg_op_imm not yet implemented");
        }

        Effect from_reg_op(const RegOp& reg_op, EffectContext ctx) {
            throw std::logic_error("from_reg_op not yet implemented");
        }

        Effect from_store(const Store& store, EffectContext ctx) {
            throw std::logic_error("from_store not yet implemented");
        }

        Effect from_load(const Load& load, EffectContext ctx) {
            return Effect {
                .reg_write = std::nullopt,
                .mem_write = std::nullopt,
                // ctx.rs1.value() throws error if the ctx is constructed illegally
                .mem_read  = MemRead {
                    .addr = (ctx.rs1.value() + load.imm),
                    .dest = load.rd,
                    .access_size = load.access_size,
                    .extend = load.zero_extend ? Extend::Zero : Extend::Sign,
                },
                .branch_outcome = std::nullopt,
                .trap = std::nullopt,
            };
        }

        Effect from_branch(const Branch& branch, EffectContext ctx) {
            throw std::logic_error("from_branch not yet implemented");
        }

        Effect from_jump_link(const JumpLink& jump_link, EffectContext ctx) {
            throw std::logic_error("from_jump_link not yet implemented");
        }

        Effect from_jump_link_register(const JumpLinkRegister& jump_link_register, EffectContext ctx) {
            throw std::logic_error("from_jump_link_register not yet implemented");
        }

        Effect from_load_upper_imm(const LoadUpperImm& load_upper_imm, EffectContext ctx) {
            throw std::logic_error("from_load_upper_imm not yet implemented");
        }

        Effect from_system(const System& system, EffectContext ctx) {
            return Effect {
                .reg_write = std::nullopt,
                .mem_write = std::nullopt,
                .mem_read = std::nullopt,
                .branch_outcome = std::nullopt,
                .trap = (system.op == SystemOp::Ecall) ? Trap::Ecall : Trap::Ebreak,
            };
        }

        Effect from_illegal_instruction(const IllegalInstruction& illegal_instruction, EffectContext ctx) {
            return Effect {
                .reg_write = std::nullopt,
                .mem_write = std::nullopt,
                .mem_read = std::nullopt,
                .branch_outcome = std::nullopt,
                .trap = Trap::IllegalInstruction
            };
        }
    } // namespace

    Effect effect_from(const Instruction& instr, EffectContext ctx) {
        return std::visit(overloaded{
            [ctx](const RegOpImm& reg_op_imm)                 { return from_reg_op_imm(reg_op_imm, ctx); },
            [ctx](const RegOp& reg_op)                        { return from_reg_op(reg_op, ctx); },
            [ctx](const Store& store)                         { return from_store(store, ctx); },
            [ctx](const Load& load)                           { return from_load(load, ctx); },
            [ctx](const Branch& branch)                       { return from_branch(branch, ctx); },
            [ctx](const JumpLink& jump_link)                  { return from_jump_link(jump_link, ctx); },
            [ctx](const JumpLinkRegister& jump_link_register) { return from_jump_link_register(jump_link_register, ctx); },
            [ctx](const LoadUpperImm& load_upper_imm)         { return from_load_upper_imm(load_upper_imm, ctx); },
            [ctx](const System& ecall)                         { return from_system(ecall, ctx); },
            [ctx](const IllegalInstruction& illegal_instruction) { return from_illegal_instruction(illegal_instruction, ctx); },
        }, instr);
    }
}