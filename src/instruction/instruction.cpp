#include "instruction.h"

class Store : public Instruction {
  public:
    Effects Execute(ExecutionCtx& ctx) override {
        const auto base = view.regs.read(rs1_);
    }
  private:
    RegIndex rs1_, rs2_;
    std::int32_t imm_;
}