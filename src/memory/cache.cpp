#include "memory/cache.h"
#include <cassert>
#include <utility>
#include <vector>
#include <cstddef>

namespace sim {

    std::optional<std::vector<std::uint8_t>> Cache::Access(MemoryAddress addr, AccessSize size) {
        std::uint32_t index = addr & index_mask_;
        std::uint32_t tag = addr & tag_mask_;
        // we use offset later when we actually need to access
        // the byte(s) needed
        // we need to decide if we allow non-aligned memory
        // accesses...
        std::uint32_t offset = addr & offset_mask_;

        std::vector<Line> set = state_[index];
        Line* line;

        for (Line l : set) {
            if (l.tag == tag) {
                // we found the right line
                line = &l;
            }
        }
        if (!line || !line->valid) {
            // cache miss! the memory controlling us will call store, not
            // our job to worry about that here
            return std::nullopt;
        }
        return line->data;
    }

    std::optional<EvictedLine> Cache::StoreLine(MemoryAddress addr, std::vector<std::uint8_t> bytes) {
        assert((addr & offset_mask_) == 0);
        assert(bytes.size() == line_bytes_);
        // check if we have a space (invalid line) at the right index
        std::uint32_t index = addr & index_mask_;
        std::uint32_t tag   = addr & tag_mask_;
        std::vector<Line> set = state_[index];
        // we have to check if the address is already stored there
        Line* empty_line;
        Line* old_valid_line;
        for (Line l : set) {
            if (!l.valid) {
                empty_line = &l;
            } else if (l.tag == tag) {
                old_valid_line = &l;
            }
        }

        std::optional<EvictedLine> evicted_line;
        // if yes, we overwrite the specific line with matching tag
        if (old_valid_line) {
            // tag is the same we don't need to overwrite
            old_valid_line->dirty = true; // the line is now dirty
            old_valid_line->data = std::move(bytes);

        } else if (empty_line) {
            // if no, we just take any invalid line and overwrite it
            empty_line->dirty = false; // first time storing
            empty_line->data = std::move(bytes);
            empty_line->tag = tag;
        } else {
            // if there are no invalid lines, we have to use our policy to choose
            // which line to evict
            size_t to_evict = replacement_policy_->ChooseVictim(index);
            // we only need to write back if the line was dirty
            // (may have to change later if we make exclusivity possible)
            if (set[to_evict].dirty) {
                evicted_line = EvictedLine {
                    .data = std::move(set[to_evict].data),
                    .addr = index + set[to_evict].tag // should work i think
                };
            }

            set[to_evict].dirty = false; // first store of this address
            set[to_evict].tag = tag;
            set[to_evict].data = std::move(bytes);
        }
        return evicted_line;
    }
}