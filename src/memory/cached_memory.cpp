#include "memory/cached_memory.h"
#include "memory/memory.h"

namespace sim {
    bool CachedMemory::Write(MemoryAddress loc, std::uint32_t val, AccessSize size) {
        // if we are write-through or write-back we change our writing
        // if we are write-allocate or not we change our caching
        return next_->Write(loc, val, size);
    }
    std::optional<std::uint32_t> CachedMemory::Read(MemoryAddress loc, AccessSize size) {
        if (cache_->Access(loc, size)) {
            // we get our line from the cache yay nice and fast but
            // atm caches don't have the actual data
        }

        // if the cache doesn't give us data we get from 'next', and we have to load
        // the relevant line into the cache
        return next_->Read(loc, size);
    }
    std::vector<std::uint8_t> CachedMemory::ReadRange(MemoryAddress start, size_t length) {
        return next_->ReadRange(start, length);
    }
    void CachedMemory::WriteRange(std::span<std::uint8_t> elems, MemoryAddress start) {
        return next_->WriteRange(elems, start);
    }
}