#pragma once

#include <cstdint>
#include <istream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace survival_core {

enum class PilotTable { Buildings, ShelterClusters, WaterNodes, Chokepoints };
using PilotValue = std::variant<std::string, double, std::int32_t, bool>;
using PilotRow = std::map<std::string, PilotValue>;
using PilotRows = std::map<std::string, PilotRow>; // Name is the UE key, never a property.
std::string_view pilot_header(PilotTable table);
// Package 15 writes one physical line per record. No partial table on invalid input.
std::optional<PilotRows> load_pilot_table(PilotTable table, std::istream& csv);

} // namespace survival_core
