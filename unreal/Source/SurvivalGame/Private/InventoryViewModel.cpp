#include "InventoryViewModel.h"

void UInventoryViewModel::Project(survival_core::InventoryViewSnapshot Value)
{
    Data = MakeShared<survival_core::InventoryViewSnapshot>(std::move(Value));
}

TArray<FInventoryItemRow> UInventoryViewModel::Items() const
{
    TArray<FInventoryItemRow> Rows;
    if (Data)
    {
        for (const auto& [Id, Item] : Data->physical.items)
        {
            auto& Row = Rows.AddDefaulted_GetRef();
            Row.ItemId = LexToString(Id.value);
            Row.Definition = UTF8_TO_TCHAR(Item.definition.c_str());
            Row.ContainerId = LexToString(Item.location.value);
            if (Item.container_id) Row.ChildContainerId = LexToString(Item.container_id->value);
            Row.Count = LexToString(Item.count);
        }
    }
    return Rows;
}

FString UInventoryViewModel::Revision() const
{
    return Data ? LexToString(Data->revision) : FString();
}

int32 UInventoryViewModel::TabletPowerPct() const
{
    return Data ? static_cast<int32>(Data->tablet_power_pct) : 0;
}
