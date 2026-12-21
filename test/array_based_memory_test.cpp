// Tests for ArrayBasedMemory: round trips, little-endian byte order,
// narrow writes, misaligned accesses, bounds checking, and the
// ReadRange/WriteRange bulk accessors.
//
// Each test is a plain function; CHECK_EQ reports a mismatch and keeps going,
// so one run shows every failure. main() returns non-zero if anything failed,
// which is what ctest looks at.

#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "memory/array_based_memory.h"

using sim::AccessSize;
using sim::ArrayBasedMemory;
using sim::MemoryAddress;

namespace {
    // Must match the size of mem_arr_ in array_based_memory.h.
    constexpr MemoryAddress kMemSize = 4096;

    int failures = 0;

    void report(const char* expr, const char* file, int line, const std::string& got, const std::string& want) {
        ++failures;
        std::cerr << file << ":" << line << ": CHECK_EQ(" << expr << ") failed\n"
                  << "    got:  " << got << "\n"
                  << "    want: " << want << "\n";
    }

    std::string show(const std::optional<std::uint32_t>& v) {
        if (!v) return "nullopt";
        char buf[16];
        std::snprintf(buf, sizeof buf, "0x%08x", *v);
        return buf;
    }

    // Compares an optional read result against an expected value (or nullopt).
    #define CHECK_EQ(actual, expected)                                              \
        do {                                                                        \
            std::optional<std::uint32_t> got_ = (actual);                           \
            std::optional<std::uint32_t> want_ = (expected);                        \
            if (got_ != want_) {                                                    \
                report(#actual ", " #expected, __FILE__, __LINE__, show(got_), show(want_)); \
            }                                                                       \
        } while (0)

    std::string show_bytes(const std::vector<std::uint8_t>& v) {
        std::string out = "{";
        for (size_t i = 0; i < v.size(); ++i) {
            char buf[8];
            std::snprintf(buf, sizeof buf, "%s%02x", i ? " " : "", v[i]);
            out += buf;
        }
        return out + "}";
    }

    // Compares a byte vector against a brace list: CHECK_BYTES(got, {0x78, 0x56}).
    // The expected list goes through __VA_ARGS__ so its commas don't split
    // the macro arguments.
    #define CHECK_BYTES(actual, ...)                                                \
        do {                                                                        \
            std::vector<std::uint8_t> got_ = (actual);                              \
            std::vector<std::uint8_t> want_ = __VA_ARGS__;                          \
            if (got_ != want_) {                                                    \
                report(#actual ", " #__VA_ARGS__, __FILE__, __LINE__, show_bytes(got_), show_bytes(want_)); \
            }                                                                       \
        } while (0)

    // Fails if the statement finishes without throwing. Any exception counts,
    // so the test doesn't care which std:: exception type is used.
    #define CHECK_THROWS(stmt)                                                      \
        do {                                                                        \
            bool threw_ = false;                                                    \
            try { stmt; } catch (const std::exception&) { threw_ = true; }          \
            if (!threw_) {                                                          \
                report(#stmt, __FILE__, __LINE__, "no exception", "an exception");  \
            }                                                                       \
        } while (0)

    // Fails if the statement throws.
    #define CHECK_NO_THROW(stmt)                                                    \
        do {                                                                        \
            try { stmt; } catch (const std::exception& e_) {                        \
                report(#stmt, __FILE__, __LINE__, std::string("threw: ") + e_.what(), "no exception"); \
            }                                                                       \
        } while (0)

    void fresh_memory_reads_zero() {
        ArrayBasedMemory mem;
        CHECK_EQ(mem.Read(0, AccessSize::Word), 0u);
        CHECK_EQ(mem.Read(100, AccessSize::Byte), 0u);
        CHECK_EQ(mem.Read(kMemSize - 4, AccessSize::Word), 0u);
    }

    void word_round_trip() {
        ArrayBasedMemory mem;
        mem.Write(0x40, 0xDEADBEEF, AccessSize::Word);
        CHECK_EQ(mem.Read(0x40, AccessSize::Word), 0xDEADBEEFu);
    }

    void half_and_byte_round_trip() {
        ArrayBasedMemory mem;
        mem.Write(0x50, 0xBEEF, AccessSize::Half);
        CHECK_EQ(mem.Read(0x50, AccessSize::Half), 0xBEEFu);
        mem.Write(0x60, 0xAB, AccessSize::Byte);
        CHECK_EQ(mem.Read(0x60, AccessSize::Byte), 0xABu);
    }

    // Lowest address holds the least significant byte.
    void little_endian_byte_order() {
        ArrayBasedMemory mem;
        mem.Write(0x10, 0x12345678, AccessSize::Word);
        CHECK_EQ(mem.Read(0x10, AccessSize::Byte), 0x78u);
        CHECK_EQ(mem.Read(0x11, AccessSize::Byte), 0x56u);
        CHECK_EQ(mem.Read(0x12, AccessSize::Byte), 0x34u);
        CHECK_EQ(mem.Read(0x13, AccessSize::Byte), 0x12u);
        CHECK_EQ(mem.Read(0x10, AccessSize::Half), 0x5678u);  // low half
        CHECK_EQ(mem.Read(0x12, AccessSize::Half), 0x1234u);  // high half
    }

    // Bytes >= 0x80, including in the top byte, must come back unchanged
    // (catches shifting a byte into an int's sign bit).
    void high_bit_bytes_survive() {
        ArrayBasedMemory mem;
        mem.Write(0x20, 0xFF00FF80, AccessSize::Word);
        CHECK_EQ(mem.Read(0x20, AccessSize::Word), 0xFF00FF80u);
        CHECK_EQ(mem.Read(0x23, AccessSize::Byte), 0xFFu);
        CHECK_EQ(mem.Read(0x20, AccessSize::Byte), 0x80u);
    }

    // A narrow write stores only the low bytes of the value and leaves the
    // neighbouring bytes alone.
    void narrow_writes_leave_neighbours_alone() {
        ArrayBasedMemory mem;
        mem.Write(0x30, 0xAAAAAAAA, AccessSize::Word);

        mem.Write(0x30, 0x12345678, AccessSize::Half);       // only 0x5678 is stored
        CHECK_EQ(mem.Read(0x30, AccessSize::Word), 0xAAAA5678u);

        mem.Write(0x33, 0xFFFFFF00, AccessSize::Byte);       // only 0x00 is stored
        CHECK_EQ(mem.Read(0x30, AccessSize::Word), 0x00AA5678u);

        CHECK_EQ(mem.Read(0x34, AccessSize::Byte), 0u);      // nothing spilled past
        CHECK_EQ(mem.Read(0x2F, AccessSize::Byte), 0u);      // or before
    }

    // Addresses that aren't a multiple of the size work like any other.
    void misaligned_accesses() {
        ArrayBasedMemory mem;
        mem.Write(0x43, 0xDEADBEEF, AccessSize::Word);
        CHECK_EQ(mem.Read(0x43, AccessSize::Word), 0xDEADBEEFu);
        CHECK_EQ(mem.Read(0x43, AccessSize::Byte), 0xEFu);
        CHECK_EQ(mem.Read(0x46, AccessSize::Byte), 0xDEu);
        CHECK_EQ(mem.Read(0x44, AccessSize::Half), 0xADBEu);
    }

    // Accesses ending exactly on the last byte are allowed.
    void last_valid_addresses() {
        ArrayBasedMemory mem;
        mem.Write(kMemSize - 4, 0x11223344, AccessSize::Word);
        CHECK_EQ(mem.Read(kMemSize - 4, AccessSize::Word), 0x11223344u);
        CHECK_EQ(mem.Read(kMemSize - 2, AccessSize::Half), 0x1122u);
        CHECK_EQ(mem.Read(kMemSize - 1, AccessSize::Byte), 0x11u);
    }

    // Any access that would touch a byte past the end fails.
    void out_of_bounds_reads() {
        ArrayBasedMemory mem;
        CHECK_EQ(mem.Read(kMemSize - 3, AccessSize::Word), std::nullopt);  // last byte one past
        CHECK_EQ(mem.Read(kMemSize - 1, AccessSize::Half), std::nullopt);
        CHECK_EQ(mem.Read(kMemSize, AccessSize::Byte), std::nullopt);
        CHECK_EQ(mem.Read(kMemSize, AccessSize::Word), std::nullopt);
    }

    // loc + bytes must not wrap around to a small, "valid" address.
    void no_wraparound_at_top_of_address_space() {
        ArrayBasedMemory mem;
        CHECK_EQ(mem.Read(0xFFFFFFFF, AccessSize::Byte), std::nullopt);
        CHECK_EQ(mem.Read(0xFFFFFFFE, AccessSize::Word), std::nullopt);
        mem.Write(0xFFFFFFFE, 0xFFFFFFFF, AccessSize::Word);
        CHECK_EQ(mem.Read(0, AccessSize::Word), 0u);   // didn't wrap and write address 0
    }

    // A write that doesn't fit changes nothing, not even the bytes that would fit.
    void out_of_bounds_write_changes_nothing() {
        ArrayBasedMemory mem;
        mem.Write(kMemSize - 2, 0xFFFFFFFF, AccessSize::Word);
        CHECK_EQ(mem.Read(kMemSize - 2, AccessSize::Half), 0u);
    }

    // ---- ReadRange ----

    // Bytes come back in address order, so a word shows up little-endian.
    void read_range_sees_little_endian_bytes() {
        ArrayBasedMemory mem;
        mem.Write(0x100, 0x12345678, AccessSize::Word);
        CHECK_BYTES(mem.ReadRange(0x100, 4), {0x78, 0x56, 0x34, 0x12});
        // One byte either side, to show the range isn't shifted or reversed.
        CHECK_BYTES(mem.ReadRange(0xFF, 6), {0x00, 0x78, 0x56, 0x34, 0x12, 0x00});
        // A range starting mid-word.
        CHECK_BYTES(mem.ReadRange(0x102, 2), {0x34, 0x12});
    }

    // The whole of a fresh memory is zero, and the result has the asked-for length.
    void read_range_whole_fresh_memory_is_zero() {
        ArrayBasedMemory mem;
        std::vector<std::uint8_t> all = mem.ReadRange(0, kMemSize);
        if (all.size() != kMemSize) {
            report("ReadRange(0, kMemSize).size()", __FILE__, __LINE__,
                   std::to_string(all.size()), std::to_string(kMemSize));
        }
        CHECK_BYTES(all, std::vector<std::uint8_t>(kMemSize, 0));
    }

    // Length 0 gives an empty vector, even right at the end of memory.
    void read_range_empty() {
        ArrayBasedMemory mem;
        CHECK_BYTES(mem.ReadRange(0, 0), {});
        CHECK_BYTES(mem.ReadRange(kMemSize, 0), {});
    }

    // A range ending exactly on the last byte is allowed.
    void read_range_up_to_last_byte() {
        ArrayBasedMemory mem;
        mem.Write(kMemSize - 1, 0xAB, AccessSize::Byte);
        CHECK_BYTES(mem.ReadRange(kMemSize - 2, 2), {0x00, 0xAB});
        CHECK_BYTES(mem.ReadRange(kMemSize - 1, 1), {0xAB});
    }

    // Any range touching a byte past the end throws.
    void read_range_out_of_bounds_throws() {
        ArrayBasedMemory mem;
        CHECK_THROWS(mem.ReadRange(kMemSize - 1, 2));      // last byte one past
        CHECK_THROWS(mem.ReadRange(kMemSize, 1));
        CHECK_THROWS(mem.ReadRange(0, kMemSize + 1));
        CHECK_THROWS(mem.ReadRange(0xFFFFFFFF, 1));
        // start + length wraps around to 8 in size_t arithmetic.
        CHECK_THROWS(mem.ReadRange(16, std::numeric_limits<size_t>::max() - 7));
    }

    // ---- WriteRange ----

    // Raw bytes go in unchanged, so reading them as a word decodes little-endian.
    void write_range_round_trip() {
        ArrayBasedMemory mem;
        std::vector<std::uint8_t> lw = {0x83, 0x22, 0x85, 0x00};   // lw x5, 8(x10)
        mem.WriteRange(lw, 0x200);
        CHECK_EQ(mem.Read(0x200, AccessSize::Word), 0x00852283u);
        CHECK_BYTES(mem.ReadRange(0x200, 4), {0x83, 0x22, 0x85, 0x00});
    }

    // Only the bytes in the span change.
    void write_range_leaves_neighbours_alone() {
        ArrayBasedMemory mem;
        std::vector<std::uint8_t> fill(8, 0xAA);
        mem.WriteRange(fill, 0x300);
        std::vector<std::uint8_t> middle = {0x01, 0x02, 0x03};
        mem.WriteRange(middle, 0x302);
        CHECK_BYTES(mem.ReadRange(0x2FF, 10),
                    {0x00, 0xAA, 0xAA, 0x01, 0x02, 0x03, 0xAA, 0xAA, 0xAA, 0x00});
    }

    // std::array, C arrays and part of a vector all convert to a span.
    void write_range_accepts_other_containers() {
        ArrayBasedMemory mem;
        std::array<std::uint8_t, 2> arr = {0x11, 0x22};
        mem.WriteRange(arr, 0x400);
        std::uint8_t raw[2] = {0x33, 0x44};
        mem.WriteRange(raw, 0x402);
        std::vector<std::uint8_t> vec = {0xEE, 0xEE, 0x55, 0x66};
        mem.WriteRange(std::span(vec).subspan(2), 0x404);   // just {0x55, 0x66}
        CHECK_BYTES(mem.ReadRange(0x400, 7), {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00});
    }

    // A range ending exactly on the last byte is allowed; an empty one
    // is fine anywhere up to the end.
    void write_range_up_to_last_byte() {
        ArrayBasedMemory mem;
        std::vector<std::uint8_t> two = {0xCA, 0xFE};
        CHECK_NO_THROW(mem.WriteRange(two, kMemSize - 2));
        CHECK_BYTES(mem.ReadRange(kMemSize - 2, 2), {0xCA, 0xFE});
        std::vector<std::uint8_t> none;
        CHECK_NO_THROW(mem.WriteRange(none, kMemSize));
    }

    // A write that doesn't fit throws and changes nothing, not even the
    // bytes that would fit.
    void write_range_out_of_bounds_throws_and_changes_nothing() {
        ArrayBasedMemory mem;
        std::vector<std::uint8_t> four = {0x01, 0x02, 0x03, 0x04};
        CHECK_THROWS(mem.WriteRange(four, kMemSize - 2));
        CHECK_BYTES(mem.ReadRange(kMemSize - 2, 2), {0x00, 0x00});
        CHECK_THROWS(mem.WriteRange(four, kMemSize));
        CHECK_THROWS(mem.WriteRange(four, 0xFFFFFFFF));
        CHECK_BYTES(mem.ReadRange(0, 4), {0x00, 0x00, 0x00, 0x00});   // didn't wrap to 0
    }
} // namespace

int main() {
    fresh_memory_reads_zero();
    word_round_trip();
    half_and_byte_round_trip();
    little_endian_byte_order();
    high_bit_bytes_survive();
    narrow_writes_leave_neighbours_alone();
    misaligned_accesses();
    last_valid_addresses();
    out_of_bounds_reads();
    no_wraparound_at_top_of_address_space();
    out_of_bounds_write_changes_nothing();

    read_range_sees_little_endian_bytes();
    read_range_whole_fresh_memory_is_zero();
    read_range_empty();
    read_range_up_to_last_byte();
    read_range_out_of_bounds_throws();

    write_range_round_trip();
    write_range_leaves_neighbours_alone();
    write_range_accepts_other_containers();
    write_range_up_to_last_byte();
    write_range_out_of_bounds_throws_and_changes_nothing();

    if (failures == 0) {
        std::cout << "array_based_memory_test: all checks passed\n";
        return 0;
    }
    std::cerr << "array_based_memory_test: " << failures << " check(s) failed\n";
    return 1;
}
