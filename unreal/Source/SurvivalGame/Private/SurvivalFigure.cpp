#include "SurvivalFigure.h"
#include "Components/AudioComponent.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"
#include "SurvivalMannequin.h"
#include "UObject/ConstructorHelpers.h"

namespace SurvivalVisual
{
static UMaterialInterface* TintMaster()
{
    // Live components retain their MID parents. Reload after world teardown/GC.
    static const TCHAR* Path = TEXT("/Game/GemenosPilot/Materials/M_SurvivalTint.M_SurvivalTint");
    static TWeakObjectPtr<UMaterialInterface> Cached = LoadObject<UMaterialInterface>(nullptr, Path);
    if (Cached.IsStale()) Cached = LoadObject<UMaterialInterface>(nullptr, Path);
    return Cached.Get();
}

void PaintSlot(UMeshComponent* Mesh, int32 Index, FLinearColor Color, float Roughness, float Metallic)
{
    auto* Master = TintMaster();
    // Reuse our instance on loot and restore updates.
    auto* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Index));
    if (!Material || (Master && Material->Parent != Master))
    {
        if (Master) Mesh->SetMaterial(Index, Master);
        Material = Mesh->CreateDynamicMaterialInstance(Index);
    }
    if (!Material) return;
    Material->SetVectorParameterValue(TEXT("Color"), Color);
    Material->SetScalarParameterValue(TEXT("Roughness"), Roughness);
    Material->SetScalarParameterValue(TEXT("Metallic"), Metallic);
    if (!Master)
    {
        Material->SetVectorParameterValue(TEXT("BaseColor"), Color);
        Material->SetVectorParameterValue(TEXT("Tint"), Color);
    }
}

void Paint(UMeshComponent* Mesh, FLinearColor Color, float Roughness, float Metallic)
{
    for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index) PaintSlot(Mesh, Index, Color, Roughness, Metallic);
}

// A soft round alpha mask. Square sprites would show their edges.
static UTexture2D* SoftDisc()
{
    static TWeakObjectPtr<UTexture2D> Cached;
    if (Cached.IsValid()) return Cached.Get();
    constexpr int32 Size = 64;
    TArray64<uint8> Pixels;
    Pixels.Reserve(Size * Size * 4);
    for (int32 Y = 0; Y < Size; ++Y)
        for (int32 X = 0; X < Size; ++X)
        {
            const float Radius = FVector2f(X + .5f - Size*.5f, Y + .5f - Size*.5f).Size() / (Size*.5f);
            const float Alpha = FMath::Square(1.f - FMath::SmoothStep(0.f, 1.f, Radius));
            for (int32 Channel = 0; Channel < 3; ++Channel) Pixels.Add(255);
            Pixels.Add(static_cast<uint8>(FMath::RoundToInt(255.f * Alpha)));
        }
    Cached = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8, NAME_None, Pixels);
    return Cached.Get();
}

UStaticMeshComponent* Sprite(USceneComponent* Parent, FVector Offset, FVector Size, FRotator Rotation)
{
    auto* Piece = Part(Parent, Offset, Size, FLinearColor::Black, TEXT("Plane"), Rotation);
    Piece->SetCastShadow(false);
    Piece->SetVisibility(false);
    // The engine's widget material is the one stock unlit translucent material with a tint and a texture.
    if (auto* Master = LoadObject<UMaterialInterface>(nullptr, GlowPath))
    {
        auto* Material = UMaterialInstanceDynamic::Create(Master, Piece);
        Material->SetTextureParameterValue(TEXT("SlateUI"), SoftDisc());
        Material->SetVectorParameterValue(TEXT("BackColor"), FLinearColor(1,1,1,0));
        Material->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.f);
        Piece->SetMaterial(0, Material);
    }
    return Piece;
}

void Glow(UStaticMeshComponent* Piece, FLinearColor Tint)
{
    auto* Material = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0));
    const bool bReady = Material && Material->Parent && Material->Parent->GetPathName() == GlowPath;
    if (bReady) Material->SetVectorParameterValue(TEXT("TintColorAndOpacity"), Tint);
    Piece->SetVisibility(bReady && Tint.A > .003f); // An opaque plane would look worse than none.
}

UStaticMeshComponent* Part(USceneComponent* Parent, FVector Offset, FVector Size, FLinearColor Color,
                            const TCHAR* Shape, FRotator Rotation, float Roughness, float Metallic)
{
    auto* Piece = NewObject<UStaticMeshComponent>(Parent->GetOwner());
    Piece->SetupAttachment(Parent);
    const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape);
    Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
    Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Piece->SetGenerateOverlapEvents(false);
    Piece->SetCanEverAffectNavigation(false);
    Piece->SetRelativeLocationAndRotation(Offset, Rotation);
    Piece->SetRelativeScale3D(Size / 100.);
    Paint(Piece, Color, Roughness, Metallic);
    Piece->RegisterComponent();
    return Piece;
}

// Short original, non-musical transients. FadeOut stops the procedural source on underrun.
void Sound(AActor* Source, float Length, float Pitch, float Gain, float Noise)
{
    constexpr int32 Rate = 24000;
    auto* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    Wave->Duration = Length;
    TArray<int16> Samples;
    Samples.SetNumUninitialized(FMath::RoundToInt(Length * Rate));
    FRandomStream Random(715);
    for (int32 I = 0; I < Samples.Num(); ++I)
    {
        const float Time = static_cast<float>(I) / Rate;
        const float T = Time / Length;
        const float Tone = FMath::Sin(2.f * UE_PI * Pitch * Time * (1.f - .42f * T));
        Samples[I] = static_cast<int16>(30000.f * FMath::Exp(-5.f * T) *
            FMath::Lerp(Tone, Random.FRandRange(-1.f, 1.f), Noise));
    }
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * 2);
    auto* Spatial = NewObject<USoundAttenuation>(Wave);
    Spatial->Attenuation.bAttenuate = true;
    Spatial->Attenuation.bSpatialize = true;
    Spatial->Attenuation.AttenuationShapeExtents = FVector(350,0,0);
    Spatial->Attenuation.FalloffDistance = 2200.f;
    if (auto* Audio = UGameplayStatics::SpawnSoundAtLocation(Source, Wave, Source->GetActorLocation(),
                                                             FRotator::ZeroRotator, Gain, 1.f, 0.f, Spatial))
        Audio->FadeOut(Length, 0.f);
}

}

USurvivalFigure::USurvivalFigure()
{
    // Hard references keep the fallback geometry available to the cooker.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Tube(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sheet(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Light(SurvivalVisual::GlowPath);
    Shapes = {Cube.Object, Ball.Object, Tube.Object, Sheet.Object};
    GlowMaterial = Light.Object;
}

void USurvivalFigure::Build(ACharacter* Person, bool Infected)
{
    using namespace SurvivalVisual;
    bInfected = Infected;
    const uint32 Seed = GetTypeHash(Person->GetActorLocation());
    if (auto* Manny = Cast<USurvivalMannequin>(Person->GetMesh()); Manny && Manny->Load(Infected && Seed % 2))
    {
        for (auto* Worn : Manny->Dress(Infected, Seed / 2)) Pieces.Add(Worn);
        Rigged = Manny;
        return;
    }
    const FLinearColor Cloth = Infected ? FromHexSRGB(TEXT("7E8270")) : FromHexSRGB(TEXT("6B7156"));
    const FLinearColor Dark = FromHexSRGB(TEXT("3A4149"));
    const FLinearColor Skin = Infected ? FLinearColor(.30f,.31f,.25f) : FLinearColor(.31f,.19f,.12f);
    Part(this, {0,0,124}, {31,46,66}, Cloth, TEXT("Sphere"));
    Part(this, {0,0,97}, {28,37,23}, Dark, TEXT("Sphere"));
    Part(this, {0,0,105}, {29,39,7}, Dark, TEXT("Cylinder"));
    Part(this, {1,0,153}, {14,14,16}, Skin, TEXT("Cylinder"));
    Part(this, {3,0,168}, {22,20,27}, Skin, TEXT("Sphere"));
    if (!Infected)
    {
        Part(this, {2,0,176}, {26,24,16}, Cloth, TEXT("Sphere"));
        Part(this, {12,0,169}, {5,20,6}, Dark);
        Part(this, {13,0,128}, {7,34,32}, Dark);
        const FLinearColor Pack = FromHexSRGB(TEXT("786C52"));
        Part(this, {-17,0,126}, {11,30,42}, Pack);
        Part(this, {-23.5,0,121}, {3.5,22,20}, Pack * .85f);
        for (int Y : {-10,0,10}) Part(this, {18.,double(Y),119.}, {6,8,14}, Cloth);
    }
    auto Pivot = [this](FVector Point)
    {
        auto* Joint = NewObject<USceneComponent>(GetOwner());
        Joint->SetupAttachment(this);
        Joint->SetRelativeLocation(Point);
        Joint->RegisterComponent();
        return Joint;
    };
    for (double Side : {-1.,1.})
    {
        auto* Leg = Pivot({0,Side*10,94});
        Legs.Add(Leg);
        Part(Leg, {0,0,-20}, {20,18,44}, Infected ? Cloth : Dark, TEXT("Cylinder"));
        Part(Leg, {2,0,-43}, {19,17,19}, Dark, TEXT("Sphere"));
        Part(Leg, {0,0,-64}, {15,15,38}, Dark, TEXT("Cylinder"));
        Part(Leg, {5,0,-87}, {28,16,14}, Dark);
        auto* Arm = Pivot({0,Side*23,142});
        Arms.Add(Arm);
        Part(Arm, FVector::ZeroVector, {20,19,21}, Cloth, TEXT("Sphere"));
        Part(Arm, {0,0,-16}, {15,15,32}, Cloth, TEXT("Cylinder"));
        Part(Arm, {0,0,-32}, {14,14,14}, Dark, TEXT("Sphere"));
        const double Bend = Infected ? 18 : (Side < 0 ? 53 : 97);
        const FRotator Elbow(Bend,0,0);
        Part(Arm, Elbow.RotateVector({0,0,-14}) + FVector(0,0,-32), {12,12,30},
             Infected ? Skin : Cloth, TEXT("Cylinder"), Elbow);
        Part(Arm, Elbow.RotateVector({0,0,-30}) + FVector(0,0,-32), {14,12,15},
             Infected ? Skin : Dark, TEXT("Sphere"));
    }
    TArray<USceneComponent*> Descendants;
    GetChildrenComponents(true, Descendants);
    for (auto* Child : Descendants)
        if (auto* Piece = Cast<UStaticMeshComponent>(Child)) Pieces.Add(Piece);
}

void USurvivalFigure::Pose(float Seconds, double Speed, double Reach)
{
    Phase += Seconds * (5. + Speed * .017);
    const double Swing = FMath::Sin(Phase) * FMath::Min(Speed * .12, 31.);
    for (int32 I = 0; I < Arms.Num(); ++I)
    {
        const double Step = I ? Swing : -Swing;
        Legs[I]->SetRelativeRotation(FRotator(Step,0,0));
        Arms[I]->SetRelativeRotation(bInfected ? FRotator(35-Step*.6+Reach*44,0,0)
                                               : FRotator(I ? 19 : 54,I ? -8 : 32,0));
    }
}

void USurvivalFigure::SetOwnerNoSee(bool Hide)
{
    for (UStaticMeshComponent* Piece : Pieces) Piece->SetOwnerNoSee(Hide);
}
