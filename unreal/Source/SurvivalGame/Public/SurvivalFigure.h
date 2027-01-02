#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SurvivalFigure.generated.h"

class ACharacter;
class UStaticMeshComponent;
class UStaticMesh;
class UMeshComponent;

namespace SurvivalVisual
{
inline FLinearColor FromHexSRGB(const TCHAR* Hex) { return FLinearColor::FromSRGBColor(FColor::FromHex(Hex)); }
void Paint(UMeshComponent* Mesh, FLinearColor Color, float Roughness = .68f, float Metallic = .08f);
UStaticMeshComponent* Part(USceneComponent* Parent, FVector Offset, FVector Size, FLinearColor Color,
                            const TCHAR* Shape = TEXT("Cube"), FRotator Rotation = FRotator::ZeroRotator,
                            float Roughness = .68f, float Metallic = .08f);
void Sound(AActor* Source, float Length, float Pitch, float Gain, float Noise);
}

/** Feet-relative presentation shared by the local survivor and placed infected. */
UCLASS()
class SURVIVALGAME_API USurvivalFigure final : public USceneComponent
{
    GENERATED_BODY()

public:
    USurvivalFigure();
    void Build(ACharacter* Person, bool Infected);
    void SetOwnerNoSee(bool Hide);
    void Pose(float Seconds, double Speed, double Flinch = 0, double Reach = 0);
private:
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Shapes;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Arms;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Legs;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
    UPROPERTY() TObjectPtr<UMeshComponent> Chest;
    bool bInfected = false;
    bool bRed = false;
    double Phase = 0;
};
