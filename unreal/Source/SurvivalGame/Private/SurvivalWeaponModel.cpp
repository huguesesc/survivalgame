#include "SurvivalWeaponModel.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "SurvivalFigure.h"

namespace
{
const FVector MuzzleAt[] = {{10.6,0,2.7}, {60,0,1.2}};
const FVector EjectAt[] = {{1,1.6,3.6}, {1,2.6,2.2}};
constexpr float FlashSeconds = .055f;
const FRotator Along(90,0,0); // Turns a cylinder onto the barrel axis.

struct FFinish { const TCHAR* Color; float Roughness; float Metallic; };
constexpr FFinish Parkerized{TEXT("2A2E34"), .34f, .65f};
constexpr FFinish Polymer{TEXT("1E2126"), .58f, 0.f};
constexpr FFinish Furniture{TEXT("1E2126"), .7f, 0.f};
constexpr FFinish Steel{TEXT("4A4F56"), .34f, .9f};
constexpr FFinish Recess{TEXT("0E0F11"), .9f, 0.f};

UStaticMeshComponent* Slab(USceneComponent* Parent, FVector At, FVector Size, const FFinish& Finish,
                          double Pitch = 0)
{
    return SurvivalVisual::Part(Parent, At, Size, SurvivalVisual::FromHexSRGB(Finish.Color), TEXT("Cube"), FRotator(Pitch,0,0),
                                Finish.Roughness, Finish.Metallic);
}
UStaticMeshComponent* Pipe(USceneComponent* Parent, FVector At, double Width, double Length, const FFinish& Finish)
{
    return SurvivalVisual::Part(Parent, At, {Width,Width,Length}, SurvivalVisual::FromHexSRGB(Finish.Color),
                                TEXT("Cylinder"), Along, Finish.Roughness, Finish.Metallic);
}
}

USceneComponent* USurvivalWeaponModel::Group(USceneComponent* Parent)
{
    auto* Node = NewObject<USceneComponent>(GetOwner());
    Node->SetupAttachment(Parent);
    Node->RegisterComponent();
    return Node;
}

void USurvivalWeaponModel::Assemble()
{
    for (int32 I = 0; I < 2; ++I)
    {
        Models.Add(Group(this));
        Actions.Add(Group(Models[I]));
        Magazines.Add(Group(Models[I]));
    }
    AssembleSidearm();
    AssembleCarbine();
    // Two planes along the barrel and one across it read as a volume from any side.
    for (const FRotator& Turn : {FRotator(0,0,0), FRotator(0,0,90), FRotator(90,0,0)})
        FlashPlanes.Add(SurvivalVisual::Sprite(this, FVector::ZeroVector, FVector(20), Turn));
}

void USurvivalWeaponModel::AssembleSidearm()
{
    USceneComponent* Frame = Models[0];
    USceneComponent* Slide = Actions[0];
    Slab(Slide, {0,0,2.7}, {18.6,2.6,2.5}, Parkerized);
    Slab(Slide, {0,0,3.9}, {18.2,1.9,.5}, Parkerized);
    for (int32 I = 0; I < 6; ++I) Slab(Slide, {-8.4+I*.75,0,2.7}, {.28,2.72,2.1}, Recess);
    for (int32 I = 0; I < 3; ++I) Slab(Slide, {6.2+I*.75,0,2.7}, {.28,2.72,2.1}, Recess);
    Slab(Slide, {1,1.2,3.4}, {3.4,.35,1.2}, Recess);
    for (const double Y : {-.62, .62}) Slab(Slide, {-8.3,Y,4.6}, {.7,.55,.9}, Recess);
    Slab(Slide, {8.3,0,4.55}, {.7,.34,.8}, Recess);
    Pipe(Frame, {5.4,0,2.7}, 1.5, 9.4, Steel);
    Pipe(Frame, {10.1,0,2.7}, .9, .1, Recess);
    Slab(Frame, {.6,0,.7}, {16.4,2.4,1.7}, Polymer);
    Slab(Frame, {-5.9,0,-4.6}, {4.9,2.8,10.6}, Polymer, -15);
    Slab(Frame, {-5.9,0,-4.8}, {4.1,3.1,7.6}, Recess, -15);
    Slab(Frame, {-9.3,0,.9}, {2.2,2,1}, Polymer, 18);
    Slab(Frame, {1,0,-2.9}, {5.6,1,.5}, Polymer);
    Slab(Frame, {3.7,0,-1.5}, {.5,1,2.9}, Polymer, -8);
    Slab(Frame, {-.3,0,-1.2}, {.6,.6,2}, Recess, 14);
    Slab(Magazines[0], {-7.2,0,-9.9}, {5.3,3,1}, Parkerized, -15);
    Slab(Magazines[0], {-6,0,-5}, {3,2,9.4}, Steel, -15);
    Slab(Frame, {5.9,0,-1.1}, {3.4,2,1.5}, Parkerized);
    Pipe(Frame, {7.9,0,-1.3}, 2.1, 2.6, Parkerized);
    Lenses.Add(SurvivalVisual::Part(Frame, {9.25,0,-1.3}, {1.7,1.7,.12}, {.5f,.52f,.5f}, TEXT("Cylinder"), Along, .1f, 0.f));
}

void USurvivalWeaponModel::AssembleCarbine()
{
    USceneComponent* Frame = Models[1];
    Slab(Frame, {0,0,1.8}, {22,3.9,4.3}, Parkerized);
    Slab(Frame, {-2,0,-1.8}, {17,3.5,4}, Parkerized);
    Slab(Frame, {6.6,0,-4.6}, {7.6,3.7,4.6}, Parkerized, 6);
    Slab(Frame, {1,1.95,2.2}, {7,.16,2.1}, Recess);
    Slab(Actions[1], {1,1.98,2.3}, {6.4,.2,1.5}, Steel);
    Slab(Actions[1], {-11.6,0,4.1}, {2.6,4.4,.7}, Parkerized);
    // Stock
    Pipe(Frame, {-16,0,1.2}, 2.9, 12, Parkerized);
    Slab(Frame, {-22.5,0,1}, {12,3.5,4}, Furniture);
    Slab(Frame, {-24.5,0,-3.2}, {7,2.6,5.5}, Furniture, -24);
    Slab(Frame, {-28.7,0,-1.6}, {1.6,3.8,12}, Polymer);
    // Grip and trigger
    Slab(Frame, {-7.6,0,-8.3}, {4,3,10.5}, Furniture, -19);
    Slab(Frame, {-1,0,-6.3}, {7.4,1,.5}, Parkerized);
    Slab(Frame, {-1.5,0,-4.7}, {.6,.6,2.6}, Recess, 12);
    // Magazine, curved in three steps
    Slab(Magazines[1], {7,0,-9}, {6.1,2.5,7}, Polymer, 7);
    Slab(Magazines[1], {8.1,0,-14.6}, {6.1,2.5,6.6}, Polymer, 14);
    Slab(Magazines[1], {9.9,0,-19.4}, {6.1,2.5,5.2}, Polymer, 22);
    Slab(Magazines[1], {11,0,-22}, {6.8,2.9,1}, Recess, 22);
    for (const double X : {5.4, 7.2}) Slab(Magazines[1], {X+.6,0,-11.5}, {.5,2.7,8}, Recess, 9);
    // Two crossed blocks give the handguard an octagonal section.
    Slab(Frame, {24.5,0,1.4}, {27,4.5,3.1}, Furniture);
    Slab(Frame, {24.5,0,1.4}, {27,3.1,4.5}, Furniture);
    for (const double X : {15., 21., 27., 33.})
    {
        Slab(Frame, {X,0,1.4}, {3.8,4.6,1}, Recess);
        Slab(Frame, {X,0,-.3}, {3.8,1,1.35}, Recess);
    }
    Slab(Frame, {13.5,0,4.3}, {49,1.7,.7}, Steel);
    for (int32 I = 0; I < 24; ++I) Slab(Frame, {-10+I*2.05,0,4.85}, {1,2.1,.5}, Parkerized);
    // Barrel
    Pipe(Frame, {46,0,1.2}, 1.7, 18, Parkerized);
    Slab(Frame, {39.5,0,1.9}, {2.6,2.1,3.2}, Parkerized);
    Pipe(Frame, {56.5,0,1.2}, 2.3, 6, Parkerized);
    for (int32 I = 0; I < 3; ++I) Pipe(Frame, {55.2+I*1.4,0,1.2}, 2.42, .5, Recess);
    Pipe(Frame, {59.52,0,1.2}, 1.1, .1, Recess);
    // Folded rear sight, front post and its ears
    Slab(Frame, {-9,0,5.5}, {3.4,2.4,.9}, Recess);
    Slab(Frame, {35.5,0,5.5}, {2,2.2,.9}, Parkerized);
    Slab(Frame, {35.5,0,6.9}, {.5,.26,2.6}, Recess);
    for (const double Y : {-.95, .95}) Slab(Frame, {35.5,Y,6.9}, {1,.22,3}, Parkerized);
    // Micro reflex optic on a slim riser. The open window is centred on SightHeight.
    Slab(Frame, {1,0,5.5}, {4.6,2.6,.8}, Parkerized);
    Slab(Frame, {1,0,6.7}, {3.2,1.3,1.8}, Parkerized);
    Slab(Frame, {1.2,0,7.85}, {4.2,2.5,.6}, Polymer);
    for (const double Z : {8.2, 10.8}) Slab(Frame, {1.8,0,Z}, {2,2.7,.15}, Polymer);
    for (const double Y : {-1.3, 1.3}) Slab(Frame, {1.8,Y,9.5}, {2,.13,2.6}, Polymer);
    Slab(Frame, {1.8,1.5,8.9}, {.8,.3,.8}, Steel);
    Glass = SurvivalVisual::Sprite(Frame, {2.5,0,9.5}, {2.5,2.5,2.5}, Along);
    Reticle = SurvivalVisual::Sprite(Frame, {2.3,0,9.5}, {.125,.125,.125}, Along);
    // Light and short angled foregrip
    Slab(Frame, {31,2.7,2.4}, {3,1.3,1.5}, Parkerized);
    Pipe(Frame, {32,4.1,2.4}, 2.3, 9, Parkerized);
    Pipe(Frame, {36.8,4.1,2.4}, 2.8, 1.8, Parkerized);
    Lenses.Add(SurvivalVisual::Part(Frame, {37.75,4.1,2.4}, {2.3,2.3,.12}, {.5f,.52f,.5f}, TEXT("Cylinder"), Along, .1f, 0.f));
    Slab(Frame, {30,0,-2}, {5,2.2,2.6}, Polymer, -28);
}

void USurvivalWeaponModel::Discharge()
{
    FlashAge = 0;
    Recoil = 1;
    const int32 I = Shown.bRifle;
    const double Roll = FMath::FRandRange(0., 90.), Grow = FMath::FRandRange(.8, 1.2) * (I ? 1.35 : 1.);
    for (int32 Plane = 0; Plane < FlashPlanes.Num(); ++Plane)
    {
        const bool bAcross = Plane == 2;
        FlashPlanes[Plane]->SetRelativeLocation(MuzzleAt[I] + FVector(bAcross ? 3 : 9*Grow, 0, 0));
        FlashPlanes[Plane]->SetRelativeScale3D((bAcross ? FVector(.17,.17,1) : FVector(.34,.11,1)) * Grow);
        FlashPlanes[Plane]->SetRelativeRotation(bAcross ? Along : FRotator(0, 0, Roll + 90*Plane));
    }
}

void USurvivalWeaponModel::Present(const FSurvivalWeaponLook& Look, float Seconds)
{
    if (Models.Num() < 2) return;
    Shown = Look;
    FlashAge += Seconds;
    Recoil = FMath::FInterpTo(Recoil, 0.f, Seconds, 22.f);
    for (int32 I = 0; I < 2; ++I)
    {
        const bool bUsed = Look.bVisible && Look.bRifle == (I == 1);
        if (Models[I]->IsVisible() != bUsed) Models[I]->SetVisibility(bUsed, true);
        if (!bUsed) continue;
        const float Open = FMath::Max3(Recoil, Look.BoltBack, Look.bLockedOpen ? 1.f : 0.f);
        Actions[I]->SetRelativeLocation({-Open * (I ? 5.5 : 4.2), 0, 0});
        const FVector Down = I ? FVector(3,0,-22) : FVector(-5,0,-16);
        Magazines[I]->SetRelativeLocation(Down * Look.MagazineOut);
        if (Magazines[I]->IsVisible() != (Look.MagazineOut < .95f))
            Magazines[I]->SetVisibility(Look.MagazineOut < .95f, true);
        SurvivalVisual::Paint(Lenses[I], Look.bLight ? FLinearColor(1.f,.97f,.86f) : FLinearColor(.16f,.17f,.18f), .08f, 0.f);
    }
    // Visibility changes above reach every child, so the sprites are always set last.
    const bool bRifle = Look.bVisible && Look.bRifle;
    // Alpha above 1 saturates the soft mask into a hard-edged dot. Low emission keeps bloom from widening it.
    SurvivalVisual::Glow(Reticle, FLinearColor(3.f,.06f,.04f, bRifle ? FMath::Lerp(.5f, 3.f, Look.Aim) : 0.f));
    SurvivalVisual::Glow(Glass, FLinearColor(.10f,.20f,.24f, bRifle ? .07f : 0.f));
    const float Heat = Look.bVisible ? FMath::Max(0.f, 1.f - FlashAge / FlashSeconds) : 0.f;
    for (auto& Plane : FlashPlanes) SurvivalVisual::Glow(Plane, FLinearColor(26.f,11.f,2.6f, Heat));
}

FVector USurvivalWeaponModel::Muzzle() const { return GetComponentTransform().TransformPosition(MuzzleAt[Shown.bRifle]); }
FVector USurvivalWeaponModel::Ejector() const { return GetComponentTransform().TransformPosition(EjectAt[Shown.bRifle]); }

FTransform USurvivalWeaponModel::Grip(bool bRight) const
{
    FVector Wrist, Fingers, Index;
    if (bRight)
    {
        Wrist = Shown.bRifle ? FVector(-16,3,-8.5) : FVector(-14.5,2.6,-3.4);
        Fingers = {1,-.06,.05};
        Index = {-.1,0,1};
    }
    else if (Shown.bRifle)
    {
        Wrist = {15.5,-5.5,-7.5};
        Fingers = {.72,.5,.34};
        Index = {.55,-.83,0};
    }
    else
    {
        Wrist = {-11.5,-5.4,-6.4};
        Fingers = {.9,.42,.1};
        Index = {-.15,0,1};
    }
    if (!bRight && Shown.MagazineOut > .01f)
    {
        const FVector Held = Shown.bRifle ? FVector(2,-5,-22) : FVector(-13,-4,-14);
        const FVector Drop = Magazines.Num() == 2 ? Magazines[Shown.bRifle]->GetRelativeLocation() : FVector::ZeroVector;
        Wrist = FMath::Lerp(Wrist, Held + Drop, double(FMath::Min(1.f, Shown.MagazineOut * 3.f)));
    }
    return FTransform(FRotationMatrix::MakeFromXZ(Fingers, Index).ToQuat(), Wrist) * GetComponentTransform();
}
