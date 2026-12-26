#include <variant>
#include <stdexcept>
#include "effect.h"
#include "instruction/instruction.h"
#include "register/register_file.h"
#include "util/overload.h"

namespace sim {
    namespace {
        Effect from_reg_op_imm(const RegOpImm& reg_op_imm, EffectContext ctx) {
            return Effect {
                .reg_write = RegWrite {
                    .reg = reg_op_imm.rd,
                    .value = alu::eval(reg_op_imm.op, ctx.rs1.value(), reg_op_imm.imm),
                },
            };
        }

        Effect from_reg_op(const RegOp& reg_op, EffectContext ctx) {
            return Effect {
                .reg_write = RegWrite {
                    .reg = reg_op.rd,
                    .value = alu::eval(reg_op.op, ctx.rs1.value(), ctx.rs2.value())
                },
            };
        }

        Effect from_store(const Store& store, EffectContext ctx) {
            return Effect {
                .mem_write = MemWrite {
                    .addr = ctx.rs1.value() + store.imm,
                    .value = ctx.rs2.value(),
                    .access_size = store.access_size
                }
            };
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
            bool taken;
            std::uint32_t rs1 = ctx.rs1.value();
            std::uint32_t rs2 = ctx.rs2.value();
            switch (branch.cond) {
                case BranchCond::Equal:
                    taken = rs1 == rs2;
                    break;
                case BranchCond::NotEqual:
                    taken = rs1 != rs2;
                    break;
                case BranchCond::LessThan:
                    if (branch.mode == Comparison::Signed) {
                        taken = static_cast<std::int32_t>(rs1) < static_cast<std::int32_t>(rs2);
                    } else {
                        taken = rs1 < rs2;
                    }
                    break;

                case BranchCond::GreaterOrEqual:
                    if (branch.mode == Comparison::Signed) {
                        taken = static_cast<std::int32_t>(rs1) >= static_cast<std::int32_t>(rs2);
                    } else {
                        taken = rs1 >= rs2;
                    }
                    break;
            }
            MemoryAddress target = ctx.pc + branch.imm;
            return Effect {
                .branch_outcome = BranchOutcome {
                    .target = target,
                    .taken = taken,
                }
            };
        }

        Effect from_jump_link(const JumpLink& jump_link, EffectContext ctx) {
            return Effect {
                .reg_write = RegWrite {
                    .reg = jump_link.rd,
                    .value = ctx.pc + 4,
                },
                .branch_outcome = BranchOutcome {
                    .target = ctx.pc + jump_link.imm,
                    .taken = true,
                }
            };
        }

        Effect from_jump_link_register(const JumpLinkRegister& jump_link_register, EffectContext ctx) {
            return Effect {
                .reg_write = RegWrite {
                    .reg = jump_link_register.rd,
                    .value = ctx.pc + 4
                },
                .branch_outcome = BranchOutcome {
                    // set lowest bit to 0 as dictated by riscv spec
                    .target = ~1 & (ctx.rs1.value() + jump_link_register.imm),
                    .taken = true,
                }
            };
        }

        Effect from_load_upper_imm(const LoadUpperImm& load_upper_imm, EffectContext ctx) {
            return Effect {
                .reg_write = RegWrite {
                    .reg = load_upper_imm.rd,
                    .value = load_upper_imm.imm + (ctx.pc * load_upper_imm.add_pc),
                },
            };
        }

        Effect from_system(const System& system, [[maybe_unused]] EffectContext ctx) {
            return Effect {
                .reg_write = std::nullopt,
                .mem_write = std::nullopt,
                .mem_read = std::nullopt,
                .branch_outcome = std::nullopt,
                .trap = (system.op == SystemOp::Ecall) ? Trap::Ecall : Trap::Ebreak,
            };
        }

        Effect from_illegal_instruction([[maybe_unused]] const IllegalInstruction& illegal_instruction, [[maybe_unused]] EffectContext ctx) {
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
            [ctx](const System& ecall)                        { return from_system(ecall, ctx); },
            []   (const Fence& _)                         { return Effect {}; },
            [ctx](const IllegalInstruction& illegal_instruction) { return from_illegal_instruction(illegal_instruction, ctx); },
        }, instr);
    }
}