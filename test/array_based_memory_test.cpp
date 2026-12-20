// Tests for ArrayBasedMemory: round trips, little-endian byte order,
// narrow writes, misaligned accesses and bounds checking.
//
// Each test is a plain function; CHECK_EQ reports a mismatch and keeps going,
// so one run shows every failure. main() returns non-zero if anything failed,
// which is what ctest looks at.

#include <cstdint>
#include <cstdio>
#include <iostream>
#include <optional>
#include <string>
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

    if (failures == 0) {
        std::cout << "array_based_memory_test: all checks passed\n";
        return 0;
    }
    std::cerr << "array_based_memory_test: " << failures << " check(s) failed\n";
    return 1;
}
