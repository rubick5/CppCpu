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
        return std::visit(overloaded {
            [](const Sw& _)   {
                Effect e;
                e.mem_write = MemWrite {
                    .addr = MemoryAddress(67),
                    .size = 5,
                    .value = 67
                };
                return e;
            },
            [](const Lw& _)   {
                Effect e;
                e.mem_read = MemRead {
                    .addr = MemoryAddress(62),
                    .r = 10,
                };
                return e;
            },
            [](const Addi& _) {
                Effect e;
                return e;
            },
            [](const Beq& _)  {
                Effect e;
                return e;
            },
        }, inst);
    }

}