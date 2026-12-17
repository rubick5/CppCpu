#include "instruction.h"
#include <string>

namespace sim {

    std::string describe(const Instruction& inst) {
      return std::visit(overloaded{
          [](const Sw& _)   { return std::string("sw"); },
          [](const Lw& _)   { return std::string("lw"); },
          [](const Addi& _) { return std::string("addi"); },
          [](const Beq& _)  { return std::string("beq"); },
      }, inst);
    }

    Effect get_effect(const Instruction& inst) {
        return std::visit(overloaded {
            [](const Sw& _)   {
                Effect e;
                e.mem_write = MemWrite {
                    .addr = MemoryAddress(67),
                    .size = 5,
                    .value = 67
                }
                return e;
            },
            [](const Lw& _)   {
                return std::string("lw");
            },
            [](const Addi& _) {
                return std::string("addi");
            },
            [](const Beq& _)  {
                return std::string("beq");
            },
        }, inst);
    }

}