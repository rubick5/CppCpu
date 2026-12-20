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
        auto r = memory_->Read(pc_);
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
        std::uint64_t instr_code = Fetch();
        Instruction instr = decode(instr_code);

        // placeholders for now, outside of pc
        EffectContext eff_ctx = EffectContext { .rs1 = 1, .rs2 = 0, .pc = pc_ };
        Effect e = effect_from(instr, eff_ctx);
        if (logging) {
            LogStatus();
            log_effect(e);
        }
    }
} // namespace sim