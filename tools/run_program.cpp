// Loads a raw binary at address 0, runs it until it stops and reports why.
//   run_program program.bin
// Returns 0 if the program ended with the exit ecall (whatever its exit code),
// 1 otherwise. An endless loop runs forever: stop it with Ctrl-C.

#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>
#include "cpu/cpu.h"
#include "memory/array_based_memory.h"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " program.bin\n";
        return 1;
    }
    std::ifstream file(argv[1], std::ios::binary);
    if (!file) {
        std::cerr << "can't open " << argv[1] << "\n";
        return 1;
    }
    std::vector<std::uint8_t> program((std::istreambuf_iterator<char>(file)),
                                      std::istreambuf_iterator<char>());

    try {
        auto memory = std::make_unique<sim::ArrayBasedMemory>();
        memory->WriteRange(program, 0);
        sim::Cpu cpu(std::move(memory));
        cpu.Run();

        switch (cpu.GetStopReason()) {
            case sim::StopReason::Exit:
                std::cout << "exited with code " << cpu.exit_code() << "\n";
                return 0;
            case sim::StopReason::Breakpoint:
                std::cout << "stopped at an ebreak\n";
                return 1;
            case sim::StopReason::Illegal:
                std::cout << "stopped at an illegal instruction\n";
                return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "simulator error: " << e.what() << "\n";
    }
    return 1;
}
