#include "physical_register.h"
#include <unordered_map>

const size_t PHYS_REG_COUNT = 32;

class CpuState {
  explicit CpuState() {}

 private:
  std::array<PhysicalRegister, PHYS_REG_COUNT> physical_registers_;
  // register_map_ maps the number of a logical register to a physical
  // register. this lets us do move elimination and things later...
  std::unordered_map<size_t, size_t> register_map_;
}