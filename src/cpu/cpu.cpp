#include <iostream>
#include "cpu.h"
#include "instruction/instruction.h"
#include "instruction/effect.h"
#include "cpu/decode.h"
#include "register/array_register_file.h"


namespace sim {
    Cpu::Cpu() : pc_(0) {
        memory_ = std::make_unique<ArrayBasedMemory>();
        register_file_ = std::make_unique<ArrayRegisterFile>();
    }

    Cpu::Cpu(std::unique_ptr<Memory> mem) : memory_(std::move(mem)), pc_(0) {
        register_file_ = std::make_unique<ArrayRegisterFile>();
    }

    std::uint32_t Cpu::Fetch() {
        auto r = memory_->Read(pc_, AccessSize::Word);
        ++pc_;
        if (r == std::nullopt) {
            // illegal pc_ state:
            std::cerr << "Illegal pc: " << pc_ << std::endl;
            exit(1);
        }
        return *r;
    }

    void Cpu::LogStatus() {
        std::cout << "PC: " << pc_ << std::endl;
    }

    void Cpu::Cycle(bool logging) {
        MemoryAddress current_pc = pc_;
        std::uint64_t instr_code = Fetch();
        Instruction instr = decode(instr_code);

        // placeholders for now, outside of pc
        EffectContext eff_ctx = EffectContext { .rs1 = 1, .rs2 = 0, .pc = current_pc };
        Effect e = effect_from(instr, eff_ctx);
        if (logging) {
            LogStatus();
            log_effect(e);
        }
        // in out-of-order we'd wait for us to be sure we can commit the effect,
        // then:
        CommitEffect(e);
    }

    void Cpu::CommitEffect(Effect e) {
        // we can go through each field in turn (order doesn't matter, it
        // only would for some made-up invalid instruction?)
        if (e.trap.has_value()) {
            std::cout << "implement traps later..." << std::endl;
            return;
        }

        if (e.reg_write.has_value()) {
            register_file_->Write(e.reg_write->reg, e.reg_write->value);
        }
        if (e.mem_write.has_value()) {
            // may need reworking when we switch memory to bytes
            memory_->Write(e.mem_write->addr, e.mem_write->value, e.mem_write->access_size);
        }
        if (e.mem_read.has_value()) {
            auto value = memory_->Read(e.mem_read->addr, e.mem_read->access_size);
            if (!value.has_value()) {
                throw std::invalid_argument("bad memory location");
            }
            register_file_->Write(e.mem_read->dest, *value);
        }
        if (e.branch_outcome.has_value()) {
            if (e.branch_outcome->taken) {
                pc_ = e.branch_outcome->target;
            }
        }
    }
} // namespace sim