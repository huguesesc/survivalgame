#pragma once

#include "types.hpp"

namespace survival_core {

// The session serializes submissions. A client submits the revision it observed.
template<class Command>
struct Transaction {
    TransactionId id;
    std::uint64_t expected_revision;
    Command command;
    Result outcome;
};

} // namespace survival_core
