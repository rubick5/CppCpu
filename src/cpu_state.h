#include "physical_register.h"
#include <cstddef>
#include <unordered_map>

using LogicalRegister = size_t;
using MemoryAddress = size_t;

const size_t PHYS_REG_COUNT = 32;

class CpuState {
  public:
    CpuState() {}

  void ExecuteAdd()

 private:
  std::array<PhysicalRegister, PHYS_REG_COUNT> physical_registers_;
  // register_map_ maps the number of a logical register to a physical
  // register. this lets us do move elimination and things later...
  std::unordered_map<LogicalRegister, size_t> register_map_;
  std::unordered_map<MemoryAddress, size_t> memory_;
};