#include "SurvivalInventoryViewModel.h"
#include "SurvivalSimulationSubsystem.h"

namespace sc = survival_core;

static_assert(static_cast<int>(ESurvivalTelemetry::VehicleEnergy) == static_cast<int>(sc::Telemetry::VehicleEnergy));

namespace
{
// Zero is never a valid core ID, so malformed text is rejected by the authority.
uint64 ParseId(const FString& Text)
{
    uint64 Value = 0;
    return Text.IsNumeric() && LexTryParseString(Value, *Text) ? Value : 0;
}

double Thousandths(uint64 Units) { return static_cast<double>(Units) / 1000.0; }
}

void USurvivalInventoryViewModel::Bind(USurvivalSimulationSubsystem* InHost)
{
    Host = InHost;
}

void USurvivalInventoryViewModel::Refresh()
{
    const auto* Slice = Host.IsValid() ? Host->Slice() : nullptr;
    if (!Slice) return;
    Data = Slice->inventory();
    OnChanged.Broadcast();
}

TArray<FSurvivalContainerPanel> USurvivalInventoryViewModel::Panels() const
{
    TArray<FSurvivalContainerPanel> Out;
    for (const auto& Source : Data.physical.panels)
    {
        auto& Panel = Out.AddDefaulted_GetRef();
        Panel.ContainerId = LexToString(static_cast<uint64>(Source.id.value));
        Panel.UsedKg = Thousandths(Source.used.weight_grams);
        Panel.MaxKg = Thousandths(Source.limits.max_weight_grams);
        Panel.UsedLitres = Thousandths(Source.used.volume_ml);
        Panel.MaxLitres = Thousandths(Source.limits.max_volume_ml);
        Panel.UsedSlots = static_cast<int32>(Source.used.slots);
        Panel.MaxSlots = static_cast<int32>(Source.limits.max_slots);
        for (const auto& Item : Source.rows)
        {
            auto& Row = Panel.Rows.AddDefaulted_GetRef();
            Row.ItemId = LexToString(static_cast<uint64>(Item.item.value));
            Row.Definition = UTF8_TO_TCHAR(Item.definition.c_str());
            Row.Count = LexToString(static_cast<uint64>(Item.count));
            Row.WeightKg = Thousandths(Item.weight_grams);
            Row.VolumeLitres = Thousandths(Item.volume_ml);
            Row.Condition = Item.condition;
            if (Item.child) Row.ChildContainerId = LexToString(static_cast<uint64>(Item.child->value));
            Row.QuickSlot = static_cast<int32>(Item.quick_slot);
        }
    }
    return Out;
}

TArray<FString> USurvivalInventoryViewModel::QuickSlots() const
{
    TArray<FString> Out;
    for (const auto Item : Data.physical.quick_slots)
        Out.Add(Item ? LexToString(static_cast<uint64>(Item.value)) : FString());
    return Out;
}

FSurvivalHealthView USurvivalInventoryViewModel::Health() const
{
    const auto& Source = Data.physical.health;
    FSurvivalHealthView Out;
    Out.Hunger = static_cast<int32>(Source.hunger);
    Out.Thirst = static_cast<int32>(Source.thirst);
    Out.Fatigue = static_cast<int32>(Source.fatigue);
    Out.Wetness = static_cast<int32>(Source.wetness);
    Out.Temperature = static_cast<int32>(Source.temperature);
    Out.BloodVolume = Source.blood_volume;
    Out.Shock = Source.shock;
    Out.bBleeding = Source.bleeding;
    Out.bFractured = Source.fractured;
    return Out;
}

TArray<FSurvivalTelemetryField> USurvivalInventoryViewModel::Telemetry() const
{
    TArray<FSurvivalTelemetryField> Out;
    for (const auto& Source : Data.telemetry)
    {
        auto& Field = Out.AddDefaulted_GetRef();
        Field.Kind = static_cast<ESurvivalTelemetry>(Source.kind);
        Field.bAvailable = Source.value.has_value();
        Field.Value = Source.value.value_or(0.0);
    }
    return Out;
}

bool USurvivalInventoryViewModel::Submit(sc::InventoryCommand Command)
{
    auto* Slice = Host.IsValid() ? Host->Slice() : nullptr;
    const bool bAccepted = Slice && Slice->submit(std::move(Command), Data.physical.revision);
    Refresh(); // Also after a rejection, which usually means the view was stale.
    return bAccepted;
}

bool USurvivalInventoryViewModel::TransferItem(const FString& ItemId, const FString& FromContainerId,
                                               const FString& ToContainerId)
{
    return Submit(sc::Transfer{{ParseId(ItemId)}, {ParseId(FromContainerId)}, {ParseId(ToContainerId)}});
}

bool USurvivalInventoryViewModel::SplitStack(const FString& ItemId, const FString& Count)
{
    return Submit(sc::Split{{ParseId(ItemId)}, ParseId(Count)});
}

bool USurvivalInventoryViewModel::MergeStacks(const FString& SourceItemId, const FString& TargetItemId)
{
    return Submit(sc::Merge{{ParseId(SourceItemId)}, {ParseId(TargetItemId)}});
}

bool USurvivalInventoryViewModel::AssignQuickSlot(int32 Slot, const FString& ItemId)
{
    return Submit(sc::Equip{sc::slice_rig, static_cast<unsigned>(FMath::Max(0, Slot)), {ParseId(ItemId)}});
}

bool USurvivalInventoryViewModel::ClearQuickSlot(int32 Slot)
{
    return Submit(sc::Unequip{sc::slice_rig, static_cast<unsigned>(FMath::Max(0, Slot))});
}

bool USurvivalInventoryViewModel::UseItem(const FString& ItemId)
{
    auto* Slice = Host.IsValid() ? Host->Slice() : nullptr;
    const bool bAccepted = Slice && Slice->use_item({ParseId(ItemId)}, Data.physical.revision);
    Refresh();
    return bAccepted;
}

void USurvivalInventoryViewModel::SetTextEntryFocused(bool bFocused)
{
    if (auto* Slice = Host.IsValid() ? Host->Slice() : nullptr) Slice->set_text_entry(bFocused);
}
