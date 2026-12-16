#include "instruction.h"
#include <string>

namespace sim {

    std::string describe(const Instruction& inst) {
      return std::visit(overloaded{
          [](const Sw& s)   { return std::format("sw x{}", s.rs2); },
          [](const Lw& l)   { return std::format("lw x{}", l.rd); },
          [](const Addi& a) { return std::format("addi x{}", a.rd); },
          [](const Beq& b)  { return std::string{"beq"}; },
      }, inst);
    }

}