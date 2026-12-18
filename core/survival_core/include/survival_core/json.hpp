#pragma once

#include <concepts>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace survival_core::json {

struct Error : std::runtime_error { using std::runtime_error::runtime_error; };

struct Value {
    using Array = std::vector<Value>;
    using Object = std::map<std::string, Value, std::less<>>;
    using Data = std::variant<std::nullptr_t, bool, std::uint64_t, std::int64_t,
                              double, std::string, Array, Object>;
    Data data{nullptr};

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool b) : data(b) {}
    template<std::integral T> Value(T n) {
        if constexpr (std::signed_integral<T>) {
            if (n < 0) {
                data = static_cast<std::int64_t>(n);
                return;
            }
        }
        data = static_cast<std::uint64_t>(n);
    }
    Value(double n) : data(n) {}
    Value(const char* s) : data(std::string(s)) {}
    Value(std::string s) : data(std::move(s)) {}
    Value(Array a) : data(std::move(a)) {}
    Value(Object o) : data(std::move(o)) {}

    template<class T> const T& as() const {
        if (auto p = std::get_if<T>(&data)) return *p;
        throw Error("wrong JSON type");
    }
    const Value& at(std::string_view key) const;
    std::uint64_t uint() const { return as<std::uint64_t>(); }
    double number() const;
    bool is_null() const { return std::holds_alternative<std::nullptr_t>(data); }
};
using Array = Value::Array;
using Object = Value::Object;

// Throws Error on malformed input, unsupported numeric range or depth > 128.
Value parse(std::string_view text);
std::string serialize(const Value& value);

} // namespace survival_core::json
