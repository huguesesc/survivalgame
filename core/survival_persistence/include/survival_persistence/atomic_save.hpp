#pragma once

#include "survival_core/session_snapshot.hpp"

#include <filesystem>

namespace survival_persistence {

// Reserve the slot and its .bak, .tmp and .lock siblings for this adapter.
survival_core::Result save(const std::filesystem::path& slot, survival_core::Session& session);
survival_core::Result load(const std::filesystem::path& slot,
                           std::unique_ptr<survival_core::Session>& destination);

} // namespace survival_persistence
