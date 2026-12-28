#include "memory/cached_memory.h"
#include "util/bits.h"
#include "memory/memory.h"

namespace sim {
    bool CachedMemory::Write(MemoryAddress loc, std::uint32_t val, AccessSize size) {
        // if we are write-through or write-back we change our writing
        // if we are write-allocate or not we change our caching
        std::vector<std::uint8_t> bytes = bits::extract_bytes(val, access_bytes(size));
        std::optional<EvictedLine> op_evicted = cache_->StoreLine(loc, bytes);
        if (op_evicted.has_value()) {
            next_->WriteLine(bytes, loc);
        }
        return true; // i guess we're fine?
    }
    std::optional<std::uint32_t> CachedMemory::Read(MemoryAddress loc, AccessSize size) {
        std::optional<std::vector<std::uint8_t>> cache_result = cache_->Access(loc, size);
        if (cache_result.has_value()) {
            return bits::bytes_to_val(cache_result.value());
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

    std::vector<std::uint8_t> CachedMemory::ReadLine(MemoryAddress start, size_t length) {
        // this is used when we have a lower level cache pointing to us
        // we check if we have the line in our cache, and then we can check our
        // backing memory on a miss
        return next_->ReadLine(start, length);
    }
    void CachedMemory::WriteLine(std::span<std::uint8_t> elems, MemoryAddress start) {
        // this is used when a lower level cache is trying to write back after they evicted
        // something dirty!!!

    }
}