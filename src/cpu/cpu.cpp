#include <iostream>
#include "cpu.h"
#include "instruction/instruction.h"
#include "instruction/effect.h"


namespace sim {
    Cpu::Cpu() : pc_(0) {
        memory_ = std::make_unique<ArrayBasedMemory>();
    }

    Cpu::Cpu(std::unique_ptr<Memory> mem) :
        pc_(0), memory_(std::move(mem)) {}

    std::uint64_t Cpu::Fetch() {
        auto r = memory_->Read(pc_);
        ++pc_;
        if (r == std::nullopt) {
            // illegal pc_ state:
            std::cerr << "Illegal pc: " << pc_ << std::endl;
            exit(1);
        }
        return *r;
    }

    void Cycle() {
        std::uint64_t instr_code = Fetch();
        Instruction instr = decode(instr_code);
        Effect e = get_effect(instr);
        std::cout << "effect: " << e << std::endl;
    }
}