// #include <whatever_i_want>
#include <iostream>
#include <memory>
#include <utility>
#include "cpu/cpu.h"
#include "memory/memory.h"
#include "memory/array_based_memory.h"
#include "test_util/register_file.h"

int main() {
    std::cout << "placeholder main file" << std::endl;
    auto abm = std::make_unique<sim::ArrayBasedMemory>();

    abm->Write(sim::MemoryAddress{0}, 1);
    abm->Write(sim::MemoryAddress{1}, 3);
    abm->Write(sim::MemoryAddress{2}, 2);

    sim::Cpu cpu = sim::Cpu(std::move(abm));
    cpu.Cycle(/*logging =*/ true);


    return 0;
}