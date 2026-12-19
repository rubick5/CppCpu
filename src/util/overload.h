#pragma once

namespace sim {
    template <class... Ts> struct overloaded : Ts... {
        using Ts::operator()...; 
    };   // standard little helper
} // namespace sim