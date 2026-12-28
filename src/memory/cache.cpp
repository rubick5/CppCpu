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
        assert(offset % access_bytes(size) == 0);

        std::vector<Line> set = state_[index];
        Line* line;
        // i know it isn't optimal but it's nice to have it the same way as in
        // Cache::StoreLine
        std::optional<size_t> way_used;

        for (size_t way = 0; way < set.size(); way++) {
            Line& l = set[way];
            if (l.tag == tag) {
                // we found the right line
                way_used = way;
                line = &l;
            }
        }
        if (!line || !line->valid) {
            // cache miss! the memory controlling us will call store, not
            // our job to worry about that here
            return std::nullopt;
        }
        replacement_policy_->OnHit(index, way_used.value());
        // we aren't checking whether it's aligned!! asserted earlier
        const auto start = line->data.begin() + offset;
        return std::vector<std::uint8_t>(start, start + access_bytes(size));
    }

    std::optional<EvictedLine> Cache::StoreLine(MemoryAddress addr, std::vector<std::uint8_t> bytes) {
        assert((addr & offset_mask_) == 0);
        assert(bytes.size() == line_bytes_);
        // check if we have a space (invalid line) at the right index
        std::uint32_t index = addr & index_mask_;
        std::uint32_t tag   = addr & tag_mask_;
        std::vector<Line> set = state_[index];
        // we have to check if the address is already stored there
        Line* empty_line = nullptr;
        Line* old_valid_line = nullptr;
        std::optional<size_t> way_used;
        for (size_t way = 0; way < set.size(); way ++) {
            Line& l = set[way];
            if (!l.valid) {
                empty_line = &l;
                way_used = way;
            } else if (l.tag == tag) {
                old_valid_line = &l;
                way_used = way;
                break;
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
            way_used = to_evict;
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
        // this'll throw if i made a mistake with way_used
        replacement_policy_->OnInsert(index, way_used.value());
        return evicted_line;
    }
}