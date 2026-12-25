#pragma once

#include <compare>
#include <cstdint>

namespace survival_core {

template<class Tag>
struct Id {
    std::uint64_t value{};
    explicit constexpr operator bool() const { return value != 0; }
    auto operator<=>(const Id&) const = default;
};

using EntityId = Id<struct EntityTag>;
using ContainerId = Id<struct ContainerTag>;
using ItemId = Id<struct ItemTag>;
using AgentId = Id<struct AgentTag>;
using TransactionId = Id<struct TransactionTag>;

class SplitMix64 {
public:
    explicit constexpr SplitMix64(std::uint64_t seed) : state_(seed) {}
    constexpr std::uint64_t next() {
        auto z = (state_ += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    // Uniform in [0, 1).
    constexpr double unit() { return static_cast<double>(next() >> 11) * 0x1p-53; }
    constexpr std::uint64_t state() const { return state_; } // Resume by constructing from it.
private:
    std::uint64_t state_;
};

enum class ErrorCode {
    Ok, InvalidArgument, NotFound, Conflict, Cycle, Capacity, InvalidStack,
    InvalidSlot, Exhausted, InvalidSave, UnsupportedVersion, IoError
};

struct [[nodiscard]] Result {
    ErrorCode error{ErrorCode::Ok};
    constexpr explicit operator bool() const { return error == ErrorCode::Ok; }
};

} // namespace survival_core
