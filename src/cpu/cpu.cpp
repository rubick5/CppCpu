#include "cpu.h"
#include <iostream>


namespace sim {
    std::uint64_t Cpu::Fetch() {
        auto r = memory_->Read(pc_);
        if (r == std::nullopt) {
            // illegal pc_ state:
            std::cerr << "Illegal pc: " << pc_ << std::endl;
            exit(1);
        }
        return *r;
    }

    Effect Execute() {
        
    }
}