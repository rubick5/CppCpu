#include <format>
#include <iostream>
#include "cpu.h"
#include "instruction/instruction.h"
#include "instruction/effect.h"
#include "cpu/decode.h"
#include "register/array_register_file.h"
#include "branch_predictor/constant_predictor.h"


namespace sim {
    Cpu::Cpu(
        std::unique_ptr<Memory> mem,
        std::unique_ptr<BranchPredictor> bp
    ) : memory_(std::move(mem)), branch_predictor_(std::move(bp)), pc_(0) {
        register_file_ = std::make_unique<ArrayRegisterFile>();
    }

    std::uint32_t Cpu::Fetch() const {
        auto r = memory_->Read(pc_, AccessSize::Word);
        if (r == std::nullopt) {
            // illegal pc_ state:
            throw std::invalid_argument(std::format("Illegal pc: {}", pc_));
        }
        return *r;
    }

    /* struct EffectContext {
        RegisterValue rs1;
        RegisterValue rs2;
        MemoryAddress pc;
    }; */
    EffectContext Cpu::GetEffectContext(Instruction instr) {
        return std::visit(
            overloaded {
                [this](const RegOpImm& i) {
                    return EffectContext {
                        .rs1 = register_file_->Read(i.rs1),
                        .rs2 = std::nullopt,
                        .pc = pc_
                    };
                },
                [this](const Fence& _) {
                    return EffectContext {
                        .pc = pc_
                    };
                },
                [this](const RegOp& i) {
                    return EffectContext {
                        .rs1 = register_file_->Read(i.rs1),
                        .rs2 = register_file_->Read(i.rs2),
                        .pc = pc_
                    };
                },
                [this](const Store& i) {
                    return EffectContext {
                        .rs1 = register_file_->Read(i.rs1),
                        .rs2 = register_file_->Read(i.rs2),
                        .pc = pc_
                    };
                },
                [this](const Load& i) {
                    return EffectContext {
                        .rs1 = register_file_->Read(i.rs1),
                        .rs2 = std::nullopt,
                        .pc = pc_
                    };
                },
                [this](const Branch& i) {
                    return EffectContext {
                        .rs1 = register_file_->Read(i.rs1),
                        .rs2 = register_file_->Read(i.rs2),
                        .pc = pc_
                    };
                },
                [this](const JumpLink& _) {
                    return EffectContext {
                        .rs1 = std::nullopt,
                        .rs2 = std::nullopt,
                        .pc = pc_
                    };
                },
                [this](const JumpLinkRegister& i) {
                    return EffectContext {
                        .rs1 = register_file_->Read(i.rs1),
                        .rs2 = std::nullopt,
                        .pc = pc_
                    };
                },
                [this](const LoadUpperImm& _) {
                    return EffectContext {
                        .rs1 = std::nullopt,
                        .rs2 = std::nullopt,
                        .pc = pc_
                    };
                },
                [this](const System& _) {
                    // register A7 is convention for system calls
                    return EffectContext {
                        .rs1 = std::nullopt,
                        .rs2 = std::nullopt,
                        .pc = pc_,
                    };
                },
                [this](const IllegalInstruction& _) {
                    return EffectContext {
                        .rs1 = std::nullopt,
                        .rs2 = std::nullopt,
                        .pc = pc_,
                    };
                }
            }, instr);

    }

    void Cpu::Cycle(bool logging) {
        if (terminated_) {
            if (logging) {
                std::cout << "Cycle attempted after termination..." << std::endl;
            }
            return;
        }
        std::uint64_t instr_code = Fetch();
        Instruction instr = decode(instr_code);

        EffectContext effect_context = GetEffectContext(instr);

        Effect e = effect_from(instr, effect_context);
        if (logging) {
            LogStatus();
            log_effect(e);
        }
        if (const Branch* branch = std::get_if<Branch>(&instr)) {
            bool taken = e.branch_outcome.value().taken;
            if (taken != branch_predictor_->Predict(pc_)) {
                ++ misprediction_count_;
            }
            branch_predictor_->Update(pc_, taken);
        }
        // in out-of-order we'd wait for us to be sure we can commit the effect,
        // then:
        CommitEffect(e);
    }

    void Cpu::LogStatus() const {}

    void Cpu::Terminate(StopReason stop_reason) {
        terminated_ = true;
        exit_code_ = register_file_->Read(kRegA0);
        stop_reason_ = stop_reason;
    }

    void Cpu::HandleEcall() {
        RegisterValue call_value = register_file_->Read(kRegA7);
        if (call_value == kExitValue) {
            Terminate(StopReason::Exit);
        } else {
            std::cout << "weird ecall not 97\n";
        }
    }

    void Cpu::CommitEffect(Effect e) {
        // we can go through each field in turn (order doesn't matter, it
        // only would for some made-up invalid instruction?)
        ++instrs_committed_;
        if (e.trap.has_value()) {
            switch (*e.trap) {
                case Trap::Ecall:
                    HandleEcall();
                    return;
                case Trap::Ebreak:
                    Terminate(StopReason::Breakpoint);
                    return;
                case Trap::IllegalInstruction:
                    Terminate(StopReason::Illegal);
                    return;
            }
        }

        if (e.reg_write.has_value()) {
            register_file_->Write(e.reg_write->reg, e.reg_write->value);
        }
        if (e.mem_write.has_value()) {
            // may need reworking when we switch memory to bytes
            bool in_bounds = memory_->Write(e.mem_write->addr, e.mem_write->value, e.mem_write->access_size);
            if (!in_bounds) {
                throw std::invalid_argument("program wrote outside of memory");
            }
        }
        if (e.mem_read.has_value()) {
            std::optional<std::uint32_t> value = memory_->Read(e.mem_read->addr, e.mem_read->access_size);
            if (!value.has_value()) {
                throw std::invalid_argument("program read outside of memory");
            }
            if (e.mem_read->extend == Extend::Sign) {
                // *8 to turn bytes into bits
                unsigned width = 8 * access_bytes(e.mem_read->access_size);
                *value = static_cast<std::uint32_t>(bits::sign_extend(*value, width));
            }
            register_file_->Write(e.mem_read->dest, *value);
        }

        if (e.branch_outcome.has_value() && e.branch_outcome->taken) {
            if (e.branch_outcome->taken) {
                pc_ = e.branch_outcome->target;
            } else {
                pc_ += 4;
            }
            
        } else {
            pc_ += 4; // advances by one word in memory
        }
    }
} // namespace sim