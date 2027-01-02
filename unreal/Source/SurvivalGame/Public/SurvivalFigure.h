#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SurvivalFigure.generated.h"

class ACharacter;
class UStaticMeshComponent;
class UStaticMesh;
class UMeshComponent;
class UMaterialInterface;
class USurvivalMannequin;

namespace SurvivalVisual
{
inline FLinearColor FromHexSRGB(const TCHAR* Hex) { return FLinearColor::FromSRGBColor(FColor::FromHex(Hex)); }
/** Stock unlit translucent material for flashes, dust and the reticle. */
inline constexpr const TCHAR* GlowPath = TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent");
void PaintSlot(UMeshComponent* Mesh, int32 Index, FLinearColor Color, float Roughness, float Metallic);
void Paint(UMeshComponent* Mesh, FLinearColor Color, float Roughness = .68f, float Metallic = .08f);
UStaticMeshComponent* Part(USceneComponent* Parent, FVector Offset, FVector Size, FLinearColor Color,
                            const TCHAR* Shape = TEXT("Cube"), FRotator Rotation = FRotator::ZeroRotator,
                            float Roughness = .68f, float Metallic = .08f);
/** A hidden soft-edged plane, 100 cm across at Size 100. Its face points along local Z. */
UStaticMeshComponent* Sprite(USceneComponent* Parent, FVector Offset, FVector Size, FRotator Rotation = FRotator::ZeroRotator);
/** Shows the sprite with this colour. Values above 1 bloom. Zero alpha hides it. */
void Glow(UStaticMeshComponent* Piece, FLinearColor Tint);
void Sound(AActor* Source, float Length, float Pitch, float Gain, float Noise);
}

/** Dresses the mannequin, or builds a primitive stand-in at the feet when it is not on disk. */
UCLASS()
class SURVIVALGAME_API USurvivalFigure final : public USceneComponent
{
    GENERATED_BODY()

public:
    USurvivalFigure();
    void Build(ACharacter* Person, bool Infected);
    void SetOwnerNoSee(bool Hide);
    void Pose(float Seconds, double Speed, double Reach = 0);
    /** Null when the stand-in is in use. */
    USurvivalMannequin* Mannequin() const { return Rigged; }
private:
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Shapes;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Arms;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Legs;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
    UPROPERTY() TObjectPtr<UMaterialInterface> GlowMaterial;
    UPROPERTY() TObjectPtr<USurvivalMannequin> Rigged;
    bool bInfected = false;
    double Phase = 0;
};
