#pragma once

#include "survival_core/json.hpp"

#include <limits>

namespace survival_core::fields {
using json::Array;
using json::Object;
using json::Value;

// FNV-1a over canonical bytes. Detects accidental differences only, never tampering.
constexpr std::uint64_t fnv1a(std::string_view bytes, std::uint64_t value = 14695981039346656037ULL) {
    for (const char c : bytes) value = (value ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
    return value;
}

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
