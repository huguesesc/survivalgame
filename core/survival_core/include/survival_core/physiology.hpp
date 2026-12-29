#pragma once

#include "shelter.hpp"

namespace survival_core {
namespace bench { struct StepProfiler; }

enum class NeedBand { Comfortable, Elevated, Critical };
enum class ThermalBand { Cold, Normal, Hot };
struct SurvivalStatus {
    NeedBand hunger, thirst, fatigue, wetness;
    ThermalBand temperature;
};
// Readout of the same felt temperature that drives body heat.
struct ThermalLoad {
    double felt_c{}, cold_stress{}, hypothermia_risk{}; // Stress and risk are 0..1.
};
struct Vitals {
    double hunger{}, thirst{}, fatigue{}, wetness{};
    double body_c{37}, insulation{}, condition{1};
};

class PhysiologyWorld {
public:
    explicit PhysiologyWorld(InventoryWorld& inventory) : inventory_(inventory) {}
    PhysiologyWorld(const PhysiologyWorld&) = delete;
    PhysiologyWorld& operator=(const PhysiologyWorld&) = delete;

    Result wear(double insulation, double condition = 1);
    Result damage_clothing(double amount);
    Result mend_clothing(double amount);
    Result consume(ItemId item, std::uint64_t revision);
    const Vitals& inspect() const { return vitals_; }
    SurvivalStatus status() const;
    ThermalLoad thermal(const Simulation& simulation, const ShelterSite* shelter) const;

private:
    friend struct PhysiologySave;
    friend struct Session;
    friend struct bench::StepProfiler; // Time the private step without exposing a second gameplay clock.
    void tick(const Simulation& simulation, const ShelterSite* shelter, bool sleeping);
    InventoryWorld& inventory_;
    Vitals vitals_;
};

struct PhysiologySave {
    static std::string save(const PhysiologyWorld& world);
    static Result load(std::string_view bytes, PhysiologyWorld& destination);
};

} // namespace survival_core
