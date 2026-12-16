#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include "util/map_util.h"

using MemoryAddress = std::uint64_t;

class Memory {
  public:
    Memory() {}

    void Write(MemoryAddress loc, std::uint64_t val) {
        // this is an insert or overwrite!!
        memory_[loc] = val;
    }

    std::optional<std::uint64_t> Read(MemoryAddress loc) {
        return lookup(memory_, loc);
    }

  private:
    std::unordered_map<MemoryAddress, std::uint64_t> memory_;
};