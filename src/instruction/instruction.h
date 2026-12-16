#pragma once

struct ExecutionCtx {
    RegisterFile& regs;
    MemoryDevice& mem;
    std::uint32_t& pc;
};


namespace sim {
    template <class... Ts> struct overloaded : Ts... { using Ts::operator()...; };   // standard little helper

    using Instruction = std::variant<Sw, Lw, Addi, Beq /*, ... */>;

    std::string describe(const Instruction& inst) {
      return std::visit(overloaded{
          [](const Sw& s)   { return std::format("sw x{}", s.rs2); },
          [](const Lw& l)   { return std::format("lw x{}", l.rd); },
          [](const Addi& a) { return std::format("addi x{}", a.rd); },
          [](const Beq& b)  { return std::string{"beq"}; },
      }, inst);
    }
}