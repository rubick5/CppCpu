#pragma once

#include "memory/memory.h"
#include "memory/cache.h"


namespace sim {

    class CachedMemory : public Memory {
      public:
        bool Write(MemoryAddress loc, std::uint32_t val, AccessSize size) override;
        std::optional<std::uint32_t> Read(MemoryAddress loc, AccessSize size) override;
        std::vector<std::uint8_t> ReadRange(MemoryAddress start, size_t length) override;
        void WriteRange(std::span<std::uint8_t> elems, MemoryAddress start) override;
        std::vector<std::uint8_t> ReadLine(MemoryAddress start, size_t length) override;
        void WriteLine(std::span<std::uint8_t> elems, MemoryAddress start) override;

      private:
        std::unique_ptr<Cache> cache_;
        std::unique_ptr<Memory> next_;
        //WriteThroughMode write_mode_;
        //WriteAllocateMode
    };
}