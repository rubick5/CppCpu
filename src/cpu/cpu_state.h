#pragma once

#include <cstdint>
#include <cstddef>
#include <unordered_map>
#include "memory/memory.h"

using LogicalRegister = size_t;

class Cpu {
  public:
    Cpu() {}



  private:
    Memory memory_;
    MemoryAddress pc_;

    std::uint64_t Fetch() {}

    std::uint64_t Decode() {}

    void Execute() {}
};