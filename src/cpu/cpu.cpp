#include <iostream>
#include "cpu.h"
#include "instruction/instruction.h"
#include "instruction/effect.h"
#include "cpu/decode.h"


namespace sim {
    Cpu::Cpu() : pc_(0) {
        memory_ = std::make_unique<ArrayBasedMemory>();
    }

    Cpu::Cpu(std::unique_ptr<Memory> mem) :
        memory_(std::move(mem)), pc_(0) {}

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
        Effect e = effect_from(instr);
        if (logging) {
            LogStatus();
            std::cout << "effect: " << std::endl;
        }
    }
} // namespace sim