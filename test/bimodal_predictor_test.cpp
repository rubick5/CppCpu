// Tests for BimodalPredictor: a table of 2-bit counters, picked by the branch's
// pc. Each counter goes from 0 (strongly not taken) to 3 (strongly taken).
//
// The tests assume every counter starts in a weak state, but not which one (1 or
// 2), so they never check the guess for a branch that hasn't been updated yet.

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include "branch_predictor/bimodal_predictor.h"
#include "cpu_test_harness.h"

using namespace sim;
using namespace cpu_test;

namespace {
    constexpr bool T = true;    // taken
    constexpr bool N = false;   // not taken

    // Makes a predictor with `size` counters. It's a template so that a missing
    // constructor is a failed test instead of a build error.
    template <typename Predictor = BimodalPredictor>
    std::unique_ptr<BranchPredictor> make_bimodal(std::size_t size) {
        if constexpr (std::is_constructible_v<Predictor, std::size_t>) {
            return std::make_unique<Predictor>(size);
        } else {
            throw std::logic_error("BimodalPredictor needs a constructor that takes the number of counters");
        }
    }

    void train(BranchPredictor& predictor, MemoryAddress pc, std::initializer_list<bool> outcomes) {
        for (bool taken : outcomes) {
            predictor.Update(pc, taken);
        }
    }

    void check_guess(const std::string& test, BranchPredictor& predictor, MemoryAddress pc, bool want) {
        if (predictor.Predict(pc) != want) {
            fail(test, "guessed " + std::string(want ? "not taken" : "taken") + " at pc " + hex(pc) +
                       ", want " + (want ? "taken" : "not taken"));
        }
    }

    // Trains a new predictor with the outcomes, then checks its guess.
    void check_after(const std::string& test, std::initializer_list<bool> outcomes, bool want) {
        auto predictor = make_bimodal(16);
        train(*predictor, 0x8, outcomes);
        std::string history;
        for (bool taken : outcomes) history += taken ? 'T' : 'N';
        check_guess(test + " (after " + history + ")", *predictor, 0x8, want);
    }

    // ---- one counter --------------------------------------------------------

    // From a weak state, one outcome is enough to set the guess.
    void learns_from_first_outcome() {
        check_after("learns_from_first_outcome", {T}, T);
        check_after("learns_from_first_outcome", {N}, N);
    }

    // The point of 2 bits: a strong counter needs two surprises to change its
    // guess, so a loop's exit doesn't spoil the guess for its next run.
    void needs_two_surprises() {
        check_after("needs_two_surprises", {T, T, T, N}, T);
        check_after("needs_two_surprises", {T, T, T, N, N}, N);
        check_after("needs_two_surprises", {N, N, N, T}, N);
        check_after("needs_two_surprises", {N, N, N, T, T}, T);
    }

    // One surprise and then the usual outcome gets back to a strong state.
    void recovers_after_surprise() {
        check_after("recovers_after_surprise", {T, T, T, N, T, N}, T);
        check_after("recovers_after_surprise", {N, N, N, T, N, T}, N);
    }

    // However long a run is, the guess stays put and two surprises still undo it.
    void long_runs_stay_at_the_ends() {
        for (bool usual : {T, N}) {
            const std::string test = usual ? "long_runs_stay_at_the_ends (taken)"
                                           : "long_runs_stay_at_the_ends (not taken)";
            auto predictor = make_bimodal(16);
            int wrong = 0;
            for (int i = 0; i < 600; ++i) {   // more than a uint8_t can count
                predictor->Update(0x8, usual);
                if (predictor->Predict(0x8) != usual) ++wrong;
            }
            if (wrong > 0) {
                fail(test, "guessed wrong " + std::to_string(wrong) + " times out of 600");
            }
            train(*predictor, 0x8, {!usual, !usual});
            check_guess(test + " then two surprises", *predictor, 0x8, !usual);
        }
    }

    // Only Update may change a counter.
    void predict_changes_nothing() {
        auto predictor = make_bimodal(16);
        train(*predictor, 0x8, {T, T, T, N});   // weakly taken
        for (int i = 0; i < 5; ++i) {
            check_guess("predict_changes_nothing", *predictor, 0x8, T);
        }
        predictor->Update(0x8, N);
        check_guess("predict_changes_nothing (one more surprise)", *predictor, 0x8, N);
    }

    // ---- choosing the counter -----------------------------------------------

    // 16 instructions in a row use all 16 counters, one each.
    void neighbouring_branches_are_separate() {
        auto predictor = make_bimodal(16);
        auto taken_at = [](MemoryAddress pc) { return (pc / 4) % 3 == 0; };
        for (int round = 0; round < 3; ++round) {
            for (MemoryAddress pc = 0; pc < 16 * 4; pc += 4) {
                predictor->Update(pc, taken_at(pc));
            }
        }
        for (MemoryAddress pc = 0; pc < 16 * 4; pc += 4) {
            check_guess("neighbouring_branches_are_separate", *predictor, pc, taken_at(pc));
        }
    }

    // With 16 counters, branches 16 instructions (64 bytes) apart share one.
    void distant_branches_share_a_counter() {
        const std::string test = "distant_branches_share_a_counter";
        auto predictor = make_bimodal(16);
        train(*predictor, 0x8, {T, T, T});
        train(*predictor, 0xC, {N, N, N});
        check_guess(test, *predictor, 0x8 + 64, T);
        check_guess(test, *predictor, 0xC + 64, N);
        check_guess(test, *predictor, 0x8 + 64 * 1000, T);

        train(*predictor, 0x8 + 64, {N, N, N});
        check_guess(test + " (after training the other branch)", *predictor, 0x8, N);
    }

    // The very last instruction address uses the last counter.
    void highest_pc_is_in_range() {
        auto predictor = make_bimodal(16);
        train(*predictor, 0xFFFFFFFC, {T, T, T});
        train(*predictor, 0x0, {N, N, N});
        check_guess("highest_pc_is_in_range", *predictor, 0xFFFFFFFC, T);
        check_guess("highest_pc_is_in_range", *predictor, 15 * 4, T);
    }

    void size_sets_number_of_counters() {
        const std::string test = "size_sets_number_of_counters";
        auto one = make_bimodal(1);   // every branch shares it
        train(*one, 0x0, {T, T, T});
        check_guess(test + " (1 counter)", *one, 0x4, T);
        train(*one, 0x4, {N, N, N});
        check_guess(test + " (1 counter)", *one, 0x0, N);

        auto many = make_bimodal(1024);   // now 64 bytes apart doesn't share
        train(*many, 0x8, {T, T, T});
        train(*many, 0x8 + 64, {N, N, N});
        check_guess(test + " (1024 counters)", *many, 0x8, T);
        check_guess(test + " (1024 counters)", *many, 0x8 + 64, N);
    }

    // ---- in the CPU -----------------------------------------------------------

    // A loop of 3 inside a loop of 4, with both branches already strongly taken.
    // The only wrong guesses are the exits: 4 from the inner loop and 1 from the
    // outer. A 1-bit predictor would also be wrong each time the inner loop
    // starts again, giving 8.
    void nested_loops_miss_only_the_exits() {
        const std::string test = "nested_loops_miss_only_the_exits";
        auto predictor = make_bimodal(16);
        train(*predictor, 0xC, {T, T, T});
        train(*predictor, 0x14, {T, T, T});
        Cpu cpu(with_program({
            0x00400393,   //        addi x7, x0, 4
            0x00300313,   // outer: addi x6, x0, 3
            0xFFF30313,   // inner: addi x6, x6, -1
            0xFE031EE3,   //        bne  x6, x0, inner
            0xFFF38393,   //        addi x7, x7, -1
            0xFE0398E3,   //        bne  x7, x0, outer
        }), std::move(predictor));
        run_without_stores(test, cpu);

        if (cpu.misprediction_count() != 5) {
            fail(test, "mispredictions = " + std::to_string(cpu.misprediction_count()) + ", want 5");
        }
    }
} // namespace

int main() {
    run_test("learns_from_first_outcome", learns_from_first_outcome);
    run_test("needs_two_surprises", needs_two_surprises);
    run_test("recovers_after_surprise", recovers_after_surprise);
    run_test("long_runs_stay_at_the_ends", long_runs_stay_at_the_ends);
    run_test("predict_changes_nothing", predict_changes_nothing);
    run_test("neighbouring_branches_are_separate", neighbouring_branches_are_separate);
    run_test("distant_branches_share_a_counter", distant_branches_share_a_counter);
    run_test("highest_pc_is_in_range", highest_pc_is_in_range);
    run_test("size_sets_number_of_counters", size_sets_number_of_counters);
    run_test("nested_loops_miss_only_the_exits", nested_loops_miss_only_the_exits);
    return finish("bimodal_predictor_test");
}
