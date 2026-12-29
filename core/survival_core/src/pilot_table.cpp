#include "survival_core/pilot_table.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <set>
#include <type_traits>
#include <vector>

namespace survival_core {

std::string_view pilot_header(PilotTable table) {
    switch (table) {
    case PilotTable::Buildings:
        return "Name,SourceId,XCm,YCm,Surface,ZCm,YawDeg,LengthCm,WidthCm,HeightCm,TemplateId,VariationId,Archetype,Variant,Floors,FootprintM2,Doors,Windows,LootZone,LootAnchors,ShelterScore,DefensibilityTier,SolarRoofKw,GeneratorVentOk,WaterCatchmentOk";
    case PilotTable::ShelterClusters:
        return "Name,SourceId,XCm,YCm,Surface,RadiusCm,BuildingCount,BuildingIds";
    case PilotTable::WaterNodes:
        return "Name,SourceId,XCm,YCm,Surface,Kind,WaterwayId,SeasonalRisk,ContaminationRisk";
    case PilotTable::Chokepoints:
        return "Name,SourceId,XCm,YCm,Surface,Kind,Vehicle,RoadIds,WaterwayId,Branches";
    }
    return {};
}

namespace {
std::vector<std::string> fields(std::string_view line) {
    std::vector<std::string> out;
    if (line.ends_with('\r')) line.remove_suffix(1);
    if (line.find_first_of("\r\0", 0, 2) != line.npos) return {};
    for (;;) {
        auto& value = out.emplace_back();
        if (line.starts_with('"')) {
            line.remove_prefix(1);
            for (;;) {
                const auto end = line.find('"');
                if (end == line.npos) return {};
                value += line.substr(0, end);
                line.remove_prefix(end + 1);
                if (!line.starts_with('"')) break;
                value += '"';
                line.remove_prefix(1);
            }
        } else {
            const auto cell = line.substr(0, line.find(','));
            if (cell.find('"') != cell.npos) return {};
            value = cell;
            line.remove_prefix(cell.size());
        }
        if (line.empty()) return out;
        if (line.front() != ',') return {};
        line.remove_prefix(1);
    }
}

template<class T>
std::optional<PilotValue> number(std::string_view cell) {
    T value{};
    const auto end = cell.data() + cell.size();
    const auto result = std::from_chars(cell.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value)) return {};
    if constexpr (std::is_integral_v<T>) {
        if (cell.starts_with('-')) return {};
    }
    return value;
}

std::optional<PilotValue> parse(PilotTable table, std::string_view key, const std::string& cell) {
    if (cell.empty() && !(table == PilotTable::Chokepoints && key == "WaterwayId")) return {};
    if (key == "GeneratorVentOk" || key == "WaterCatchmentOk" || key == "Vehicle") {
        if (cell != "True" && cell != "False") return {};
        return cell == "True";
    }
    if (key == "Floors" || key == "Doors" || key == "Windows" || key == "LootAnchors" ||
        key == "BuildingCount" || key == "Branches") return number<std::int32_t>(cell);
    if (key.ends_with("Cm") || key == "YawDeg" || key == "FootprintM2" ||
        key == "ShelterScore" || key == "SolarRoofKw") return number<double>(cell);
    return cell;
}
} // namespace

std::optional<PilotRows> load_pilot_table(PilotTable table, std::istream& csv) {
    std::string line;
    if (!std::getline(csv, line) || pilot_header(table).empty()) return {};
    if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
    const auto columns = fields(pilot_header(table));
    if (fields(line) != columns) return {};
    PilotRows rows;
    std::set<std::string> names, sources;
    while (std::getline(csv, line)) {
        const auto cells = fields(line);
        if (cells.size() != columns.size() || !sources.insert(cells[1]).second) return {};
        auto name = cells.front();
        if (name.empty() || name.size() >= 1024) return {};
        for (auto& c : name) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
            if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '_') return {};
        }
        if (name.front() < 'a' || name == "none" || !names.insert(name).second) return {};
        auto& row = rows[cells.front()];
        for (std::size_t i = 1; i < columns.size(); ++i) {
            auto value = parse(table, columns[i], cells[i]);
            if (!value) return {};
            row.emplace(columns[i], std::move(*value));
        }
        if (table == PilotTable::ShelterClusters) {
            const auto& ids = std::get<std::string>(row.at("BuildingIds"));
            if (ids.starts_with('|') || ids.ends_with('|') || ids.find("||") != ids.npos ||
                std::count(ids.begin(), ids.end(), '|') + 1 != std::get<std::int32_t>(row.at("BuildingCount"))) return {};
        }
    }
    if (!csv.eof() || csv.bad()) return {};
    return rows;
}

} // namespace survival_core
