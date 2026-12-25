#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GemenosRows.generated.h"

// The CSV Name column is the DataTable key. Keep source IDs and pipe lists lossless.

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FGemenosBuildingRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString SourceId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double XCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double YCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString Surface;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double ZCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double YawDeg = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double LengthCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double WidthCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double HeightCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString TemplateId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString VariationId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString Archetype;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString Variant;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    int32 Floors = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double FootprintM2 = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    int32 Doors = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    int32 Windows = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString LootZone;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    int32 LootAnchors = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double ShelterScore = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString DefensibilityTier;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double SolarRoofKw = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    bool GeneratorVentOk = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    bool WaterCatchmentOk = false;
};

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FGemenosShelterClusterRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString SourceId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double XCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double YCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString Surface;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double RadiusCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    int32 BuildingCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString BuildingIds;
};

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FGemenosWaterNodeRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString SourceId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double XCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double YCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString Surface;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString Kind;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString WaterwayId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString SeasonalRisk;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString ContaminationRisk;
};

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FGemenosChokepointRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString SourceId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double XCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    double YCm = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString Surface;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString Kind;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    bool Vehicle = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString RoadIds;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    FString WaterwayId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gemenos")
    int32 Branches = 0;
};
