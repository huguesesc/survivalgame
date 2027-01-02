#include "SurvivalFigure.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPath.h"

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

static const FLinearColor InfectedCloth = FromHexSRGB(TEXT("6B1D1A"));

void Paint(UMeshComponent* Mesh, FLinearColor Color, float Roughness, float Metallic)
{
    auto* Master = TintMaster();
    for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
    {
        // Reuse our instance on flinch, loot and restore updates.
        auto* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Index));
        if (!Material || (Master && Material->Parent != Master))
        {
            if (Master) Mesh->SetMaterial(Index, Master);
            Material = Mesh->CreateDynamicMaterialInstance(Index);
        }
        if (!Material) continue;
        Material->SetVectorParameterValue(TEXT("Color"), Color);
        Material->SetScalarParameterValue(TEXT("Roughness"), Roughness);
        Material->SetScalarParameterValue(TEXT("Metallic"), Metallic);
        if (!Master)
        {
            Material->SetVectorParameterValue(TEXT("BaseColor"), Color);
            Material->SetVectorParameterValue(TEXT("Tint"), Color);
        }
    }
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

static UObject* Optional(const FString& Path)
{
    const FSoftObjectPath Ref(Path);
    return FPackageName::DoesPackageExist(Ref.GetLongPackageName()) ? Ref.TryLoad() : nullptr;
}

static bool Mannequin(USkeletalMeshComponent* Mesh)
{
    for (const TCHAR* Folder : {TEXT("/Game/ExternalAssets/Mannequins"), TEXT("/Game/Characters/Mannequins"),
                                TEXT("/Game/ExternalAssets/Characters/Mannequins"), TEXT("/Game/Mannequins")})
    {
        const FString Root(Folder);
        auto* Asset = Cast<USkeletalMesh>(Optional(Root / TEXT("Meshes/SKM_Manny.SKM_Manny")));
        if (!Asset || !Asset->GetSkeleton() || Asset->GetMaterials().IsEmpty()) continue;
        Mesh->SetSkeletalMeshAsset(Asset);
        Mesh->SetRelativeRotation(FRotator(0,-90,0));
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        auto* Blueprint = Cast<UClass>(Optional(Root / TEXT("Animations/ABP_Manny.ABP_Manny_C")));
        if (Blueprint && Blueprint->IsChildOf(UAnimInstance::StaticClass()))
            Mesh->SetAnimInstanceClass(Blueprint);
        else
            for (const TCHAR* Anim : {TEXT("Animations/Manny/MM_Idle.MM_Idle"), TEXT("Animations/MM_Idle.MM_Idle")})
                if (auto* Idle = Cast<UAnimSequence>(Optional(Root / Anim)))
                {
                    if (Idle->GetSkeleton() != Asset->GetSkeleton()) continue;
                    Mesh->PlayAnimation(Idle, true);
                    break;
                }
        return true;
    }
    return false;
}
}

USurvivalFigure::USurvivalFigure()
{
    // Hard references keep the fallback geometry available to the cooker.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Tube(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    Shapes = {Cube.Object, Ball.Object, Tube.Object};
}

void USurvivalFigure::Build(ACharacter* Person, bool Infected)
{
    using namespace SurvivalVisual;
    bInfected = Infected;
    const FLinearColor Cloth = Infected ? InfectedCloth : FromHexSRGB(TEXT("2F4028"));
    const FLinearColor Dark = FromHexSRGB(TEXT("222830"));
    const FLinearColor Skin = Infected ? FLinearColor(.52f,.54f,.36f) : FLinearColor(.31f,.19f,.12f);
    auto* Mesh = Person->GetMesh();
    const bool Skeletal = Mannequin(Mesh);
    if (Skeletal)
    {
        Chest = Mesh;
        Paint(Mesh, Cloth);
    }
    else
    {
        Chest = Part(this, {0,0,124}, {31,46,66}, Cloth, TEXT("Sphere"));
        Part(this, {0,0,97}, {28,37,23}, Dark, TEXT("Sphere"));
        Part(this, {0,0,105}, {29,39,7}, Dark, TEXT("Cylinder"));
        Part(this, {1,0,153}, {14,14,16}, Skin, TEXT("Cylinder"));
        Part(this, {3,0,168}, {22,20,27}, Skin, TEXT("Sphere"));
        if (!Infected)
        {
            Part(this, {2,0,176}, {26,24,16}, Cloth, TEXT("Sphere"));
            Part(this, {12,0,169}, {5,20,6}, Dark);
            Part(this, {13,0,128}, {7,34,32}, Dark);
            const FLinearColor Pack = FromHexSRGB(TEXT("6E5A40"));
            Part(this, {-19,0,126}, {17,37,47}, Pack);
            Part(this, {-27,0,121}, {6,32,25}, Pack * .8f);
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
    }
    if (Infected)
    {
        for (double Y : {-4.,4.}) Part(this, {13,Y,170}, {4,4,3}, {1,.95f,.6f}, TEXT("Sphere"));
        auto* Glow = NewObject<UPointLightComponent>(Person);
        Glow->SetupAttachment(this);
        Glow->SetMobility(EComponentMobility::Movable);
        Glow->SetRelativeLocation({19,0,170});
        Glow->SetAttenuationRadius(24.f);
        Glow->SetCastShadows(false);
        Glow->SetIntensity(35.f);
        Glow->SetLightColor({.8f,1.f,.54f});
        Glow->RegisterComponent();
    }
    TArray<USceneComponent*> Descendants;
    GetChildrenComponents(true, Descendants);
    for (auto* Child : Descendants)
        if (auto* Piece = Cast<UStaticMeshComponent>(Child)) Pieces.Add(Piece);
}

void USurvivalFigure::Pose(float Seconds, double Speed, double Flinch, double Reach)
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
    if (bInfected && bRed != (Flinch > .55))
    {
        bRed = !bRed;
        if (Chest) SurvivalVisual::Paint(Chest, bRed ? FLinearColor(.94f,.03f,.02f) : SurvivalVisual::InfectedCloth);
    }
}

void USurvivalFigure::SetOwnerNoSee(bool Hide)
{
    for (UStaticMeshComponent* Piece : Pieces) Piece->SetOwnerNoSee(Hide);
}
