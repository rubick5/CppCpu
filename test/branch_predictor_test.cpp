// Tests for branch predictors and for how the CPU uses them: which instructions
// it asks about, what it tells the predictor afterwards, and what it counts.
// See cpu_test_harness.h for how programs are set up and ended.
//
// Every encoding came from LLVM's RISC-V assembler:
//   echo 'beq x0, x0, 8' | llvm-mc -triple=riscv32 -mattr=-c -show-encoding
// (it prints the bytes little-endian; the constants here are the 32-bit words).

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "branch_predictor/branch_predictor.h"
#include "branch_predictor/constant_predictor.h"
#include "cpu_test_harness.h"

using namespace sim;
using namespace cpu_test;

namespace {
    // with_program ends every program with lw + ecall, and both are committed.
    constexpr std::uint64_t kExitInstrs = 2;

    // Runs its body 3 times: the bne at 0xC is taken, taken, then not taken.
    const std::initializer_list<std::uint32_t> kLoop = {
        0x00300313,   //       addi x6, x0, 3
        0x00128293,   // loop: addi x5, x5, 1
        0xFFF30313,   //       addi x6, x6, -1
        0xFE031CE3,   //       bne  x6, x0, loop
    };

    // Each kind of branch once. All of them compare x0 with x0 and target the
    // next instruction, so the program goes straight through either way.
    const std::initializer_list<std::uint32_t> kEachBranch = {
        0x00000263,   // beq  x0, x0, 4     taken
        0x00001263,   // bne  x0, x0, 4     not taken
        0x00004263,   // blt  x0, x0, 4     not taken
        0x00005263,   // bge  x0, x0, 4     taken
        0x00006263,   // bltu x0, x0, 4     not taken
        0x00007263,   // bgeu x0, x0, 4     taken
    };

    // Jumps but no conditional branches.
    const std::initializer_list<std::uint32_t> kJumps = {
        0x008000EF,   // jal  x1, 8         to 0x8
        0x06300293,   // addi x5, x0, 99    skipped
        0x01000167,   // jalr x2, 16(x0)    to 0x10
        0x06300293,   // addi x5, x0, 99    skipped
    };

    // One call the CPU made to its predictor. For Update, `taken` is what the
    // CPU passed in; for Predict, it's what the predictor answered.
    struct Call {
        bool is_update;
        MemoryAddress pc;
        bool taken;
        bool operator==(const Call&) const = default;
    };

    std::string describe(const std::vector<Call>& calls) {
        std::string out;
        for (const Call& call : calls) {
            out += call.is_update ? " Update(" : " Predict(";
            out += hex(call.pc);
            if (call.is_update) out += call.taken ? ", taken" : ", not taken";
            out += ")";
        }
        return out.empty() ? " nothing" : out;
    }

    // Always gives the same answer and writes down every call. The log lives
    // outside because the CPU owns the predictor.
    class RecordingPredictor : public BranchPredictor {
      public:
        RecordingPredictor(bool answer, std::vector<Call>& log) : answer_(answer), log_(log) {}
        bool Predict(MemoryAddress pc) override {
            log_.push_back({false, pc, answer_});
            return answer_;
        }
        void Update(MemoryAddress pc, bool taken) override { log_.push_back({true, pc, taken}); }

      private:
        bool answer_;
        std::vector<Call>& log_;
    };

    // Guesses whatever the last branch did, starting with not taken. It only
    // works if the CPU tells it what happened.
    class LastOutcomePredictor : public BranchPredictor {
      public:
        bool Predict(MemoryAddress) override { return last_; }
        void Update(MemoryAddress, bool taken) override { last_ = taken; }

      private:
        bool last_ = false;
    };

    void check_count(const std::string& test, const char* what, std::uint64_t got, std::uint64_t want) {
        if (got != want) {
            fail(test, std::string(what) + " = " + std::to_string(got) + ", want " + std::to_string(want));
        }
    }

    std::vector<Call> record_calls(const std::string& test, std::initializer_list<std::uint32_t> program) {
        std::vector<Call> log;
        Cpu cpu(with_program(program), std::make_unique<RecordingPredictor>(true, log));
        run_without_stores(test, cpu);
        return log;
    }

    void check_calls(const std::string& test, const std::vector<Call>& got, const std::vector<Call>& want) {
        if (got != want) {
            fail(test, "\n  cpu called:" + describe(got) + "\n  want:      " + describe(want));
        }
    }

    // Only the Predict calls, or only the Update calls.
    std::vector<Call> only(bool updates, const std::vector<Call>& calls) {
        std::vector<Call> out;
        for (const Call& call : calls) {
            if (call.is_update == updates) out.push_back(call);
        }
        return out;
    }

    std::uint64_t count_mispredictions(const std::string& test, std::initializer_list<std::uint32_t> program,
                                       std::unique_ptr<BranchPredictor> predictor) {
        Cpu cpu(with_program(program), std::move(predictor));
        run_without_stores(test, cpu);
        return cpu.misprediction_count();
    }

    // ---- ConstantPredictor on its own ---------------------------------------

    void constant_predictor_never_changes() {
        for (bool setting : {true, false}) {
            ConstantPredictor predictor(setting);
            for (MemoryAddress pc : {0x0u, 0x4u, 0xFFFFFFFCu}) {
                for (int i = 0; i < 4; ++i) {
                    if (predictor.Predict(pc) != setting) {
                        fail("constant_predictor_never_changes", "gave the wrong answer at pc " + hex(pc));
                    }
                    predictor.Update(pc, !setting);   // it must ignore this
                }
            }
        }
    }

    // ---- which calls the CPU makes ------------------------------------------

    void predicts_every_branch() {
        check_calls("predicts_every_branch (loop)", only(false, record_calls("predicts_every_branch", kLoop)),
                    {{false, 0xC, true}, {false, 0xC, true}, {false, 0xC, true}});
        check_calls("predicts_every_branch (each kind)", only(false, record_calls("predicts_every_branch", kEachBranch)),
                    {{false, 0x0, true}, {false, 0x4, true}, {false, 0x8, true},
                     {false, 0xC, true}, {false, 0x10, true}, {false, 0x14, true}});
    }

    // Update gets the branch's own pc and what it really did.
    void updates_with_real_outcome() {
        check_calls("updates_with_real_outcome (loop)", only(true, record_calls("updates_with_real_outcome", kLoop)),
                    {{true, 0xC, true}, {true, 0xC, true}, {true, 0xC, false}});
        check_calls("updates_with_real_outcome (each kind)",
                    only(true, record_calls("updates_with_real_outcome", kEachBranch)),
                    {{true, 0x0, true}, {true, 0x4, false}, {true, 0x8, false},
                     {true, 0xC, true}, {true, 0x10, false}, {true, 0x14, true}});
    }

    // The guess comes first: Update would give the answer away.
    void predicts_before_updating() {
        check_calls("predicts_before_updating", record_calls("predicts_before_updating", kLoop),
                    {{false, 0xC, true}, {true, 0xC, true},
                     {false, 0xC, true}, {true, 0xC, true},
                     {false, 0xC, true}, {true, 0xC, false}});
    }

    // jal and jalr are always taken, so there's nothing to guess.
    void jumps_do_not_use_predictor() {
        check_calls("jumps_do_not_use_predictor", record_calls("jumps_do_not_use_predictor", kJumps), {});
    }

    // ---- misprediction_count ------------------------------------------------

    void counts_mispredictions() {
        const std::string test = "counts_mispredictions";
        auto constant = [](bool setting) { return std::make_unique<ConstantPredictor>(setting); };
        check_count(test, "loop, always taken", count_mispredictions(test, kLoop, constant(true)), 1);
        check_count(test, "loop, never taken", count_mispredictions(test, kLoop, constant(false)), 2);
        check_count(test, "each kind, always taken", count_mispredictions(test, kEachBranch, constant(true)), 3);
        check_count(test, "each kind, never taken", count_mispredictions(test, kEachBranch, constant(false)), 3);
        check_count(test, "no branches", count_mispredictions(test, {0x00128293}, constant(false)), 0);
    }

    void jumps_are_not_mispredicted() {
        const std::string test = "jumps_are_not_mispredicted";
        for (bool setting : {true, false}) {
            check_count(test, setting ? "always taken" : "never taken",
                        count_mispredictions(test, kJumps, std::make_unique<ConstantPredictor>(setting)), 0);
        }
    }

    // Guesses not taken, taken, taken for a loop that goes taken, taken, not
    // taken: wrong the first and last time. It's 2 without Update as well, so
    // the second program is a branch that's always taken: wrong only once.
    void predictor_can_learn() {
        const std::string test = "predictor_can_learn";
        check_count(test, "loop", count_mispredictions(test, kLoop, std::make_unique<LastOutcomePredictor>()), 2);
        check_count(test, "three taken branches",
                    count_mispredictions(test, {0x00000263, 0x00000263, 0x00000263},   // beq x0, x0, 4
                                         std::make_unique<LastOutcomePredictor>()), 1);
    }

    // A wrong guess costs time on real hardware but never changes the result.
    void guesses_do_not_change_results() {
        for (bool setting : {true, false}) {
            Cpu cpu(with_program(kLoop), std::make_unique<ConstantPredictor>(setting));
            run_without_stores("guesses_do_not_change_results", cpu);
            check_reg("guesses_do_not_change_results", cpu, 5, 3);
            check_reg("guesses_do_not_change_results", cpu, 6, 0);
        }
    }

    // ---- instrs_committed ---------------------------------------------------

    void counts_committed_instructions() {
        const std::string test = "counts_committed_instructions";
        auto check = [&](const char* what, std::initializer_list<std::uint32_t> program, std::uint64_t want) {
            Cpu cpu(with_program(program));
            check_count(test, "before running", cpu.instrs_committed(), 0);
            run_without_stores(test, cpu);
            check_count(test, what, cpu.instrs_committed(), want + kExitInstrs);
            cpu.Cycle();   // does nothing once the program has ended
            check_count(test, "after an extra Cycle()", cpu.instrs_committed(), want + kExitInstrs);
        };
        check("empty program", {}, 0);
        check("each kind of branch", kEachBranch, 6);
        check("loop", kLoop, 1 + 3 * 3);     // every time round counts
        check("jumps", kJumps, 2);           // skipped instructions don't
    }
} // namespace

int main() {
    run_test("constant_predictor_never_changes", constant_predictor_never_changes);
    run_test("predicts_every_branch", predicts_every_branch);
    run_test("updates_with_real_outcome", updates_with_real_outcome);
    run_test("predicts_before_updating", predicts_before_updating);
    run_test("jumps_do_not_use_predictor", jumps_do_not_use_predictor);
    run_test("counts_mispredictions", counts_mispredictions);
    run_test("jumps_are_not_mispredicted", jumps_are_not_mispredicted);
    run_test("predictor_can_learn", predictor_can_learn);
    run_test("guesses_do_not_change_results", guesses_do_not_change_results);
    run_test("counts_committed_instructions", counts_committed_instructions);
    return finish("branch_predictor_test");
}
