#pragma once

#include <unordered_map>
#include <optional>

namespace sim {

    template <typename Map, typename Key>
    auto lookup(Map& m, const Key& key) -> std::optional<typename Map::mapped_type> {
        auto it = m.find(key);
        return it == m.end() ? std::nullopt : std::optional {it->second};
    }
} // namespace sim