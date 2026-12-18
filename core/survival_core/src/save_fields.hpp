#pragma once

#include "survival_core/json.hpp"

#include <limits>

namespace survival_core::fields {
using json::Array;
using json::Object;
using json::Value;

inline void check(bool valid) {
    if (!valid) throw json::Error("invalid save field");
}

inline unsigned small(const Value& value) {
    auto n = value.uint();
    check(n <= std::numeric_limits<unsigned>::max());
    return static_cast<unsigned>(n);
}

template<class T>
T enumeration(const Value& value, T last) {
    auto n = value.uint();
    check(n <= static_cast<unsigned>(last));
    return static_cast<T>(n);
}

template<class T>
unsigned code(T value) {
    return static_cast<unsigned>(value);
}
} // namespace survival_core::fields
