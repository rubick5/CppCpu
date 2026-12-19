#include <stdexcept>
#include "instruction.h"
#include "instruction/effect.h"

namespace sim {
    /*
    std::string describe(const Instruction& inst) {
      return std::visit(overloaded{
          [](const Sw& _)   { return std::string("sw"); },
          [](const Lw& _)   { return std::string("lw"); },
          [](const Addi& _) { return std::string("addi"); },
          [](const Beq& _)  { return std::string("beq"); },
      }, inst);
    } */

    Effect get_effect(const Instruction& inst) {
        throw std::logic_error("get_effect not implemented");
    }
}