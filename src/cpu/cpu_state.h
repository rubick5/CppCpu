#pragma once

#include "memory/memory.h"
#include <cstdint>
#include <cstddef>
#include <unordered_map>

using LogicalRegister = size_t;

class CpuState {
  public:
    CpuState() {}

 private:
  Memory memory_;
};