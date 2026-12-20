// #include <whatever_i_want>
#include <iostream>
#include <memory>
#include <utility>
#include "cpu/cpu.h"
#include "memory/memory.h"
#include "memory/array_based_memory.h"

inline constexpr std::uint32_t kLoadLw       = 0x00852283;  // lw    x5, 8(x10)     I-type, Load


int main() {
    auto abm = std::make_unique<sim::ArrayBasedMemory>();

    abm->Write(sim::MemoryAddress{0}, kLoadLw, sim::AccessSize::Word);

    sim::Cpu cpu = sim::Cpu(std::move(abm));
    cpu.Cycle(/*logging =*/ true);


    return 0;
}