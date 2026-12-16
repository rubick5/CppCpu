#pragma once

#include <variant>

namespace sim {
    class IDK {};
    using Effect = std::variant<IDK>;
}