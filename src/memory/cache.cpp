#include "memory/cache.h"

namespace sim {

    bool Cache::Access(MemoryAddress addr, AccessSize size) {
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
        if (line == NULL) {
            return false;
        }
        return line->valid;
    }
}