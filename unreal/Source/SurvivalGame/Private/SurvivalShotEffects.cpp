#include "SurvivalShotEffects.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "SurvivalAudio.h"
#include "SurvivalFigure.h"

namespace
{
constexpr int32 PoolSizes[] = {3, 10, 30, 32}; // Order follows EKind.
constexpr double TracerLength = 900;
constexpr double TracerSpeed = 30000; // Slower than a real round so the streak can be seen.
}

void USurvivalShotEffects::Assemble()
{
    for (int32 Kind = 0; Kind < UE_ARRAY_COUNT(PoolSizes); ++Kind)
        for (int32 I = 0; I < PoolSizes[Kind]; ++I)
        {
            const bool bBrass = Kind == static_cast<int32>(EKind::Casing);
            auto* Mesh = bBrass ? SurvivalVisual::Part(this, FVector::ZeroVector, FVector(1), {.62f,.42f,.13f},
                                                       TEXT("Cylinder"), FRotator::ZeroRotator, .28f, .95f)
                                : SurvivalVisual::Sprite(this, FVector::ZeroVector, FVector(1));
            Mesh->SetVisibility(false);
            Mesh->SetUsingAbsoluteLocation(true);
            Mesh->SetUsingAbsoluteRotation(true);
            Mesh->SetUsingAbsoluteScale(true);
            Meshes.Add(Mesh);
            Pieces.AddDefaulted_GetRef().Kind = static_cast<EKind>(Kind);
        }
}

int32 USurvivalShotEffects::Claim(EKind Kind, float Life)
{
    int32 Best = INDEX_NONE;
    for (int32 I = 0; I < Pieces.Num(); ++I)
    {
        if (Pieces[I].Kind != Kind) continue;
        if (Pieces[I].Life <= 0) { Best = I; break; }
        if (Best == INDEX_NONE || Pieces[I].Age > Pieces[Best].Age) Best = I;
    }
    if (Best == INDEX_NONE) return Best; // Not assembled yet.
    Pieces[Best] = FPiece();
    Pieces[Best].Kind = Kind;
    Pieces[Best].Life = Life;
    return Best;
}

void USurvivalShotEffects::Tracer(const FVector& From, const FVector& To)
{
    const double Distance = FVector::Dist(From, To);
    if (Distance < 250) return;
    const int32 I = Claim(EKind::Tracer, static_cast<float>(FMath::Clamp(Distance / TracerSpeed, .035, .25)));
    if (I == INDEX_NONE) return;
    Pieces[I].Position = From;
    Pieces[I].Axis = (To - From) / Distance;
    Pieces[I].Size = Distance;
}

void USurvivalShotEffects::Casing(const FVector& From, const FRotator& Facing, const FVector& Carried, bool bRifle)
{
    const int32 I = Claim(EKind::Casing, 1.6f);
    if (I == INDEX_NONE) return;
    FPiece& Piece = Pieces[I];
    Piece.Position = From;
    Piece.Velocity = Carried + Facing.RotateVector(FVector(FMath::FRandRange(-70., -10.), FMath::FRandRange(170., 260.),
                                                           FMath::FRandRange(110., 190.)));
    Piece.Axis = FMath::VRand();
    Piece.Size = bRifle ? 1 : .55;
    FHitResult Ground;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivalBrass), false, GetOwner());
    Piece.Floor = GetWorld()->LineTraceSingleByChannel(Ground, From, From - FVector(0,0,400), ECC_Visibility, Query)
        ? Ground.ImpactPoint.Z + .5 : From.Z - 400;
}

void USurvivalShotEffects::Strike(const FVector& Point, const FVector& Normal, FLinearColor Dust, bool bMark)
{
    for (int32 Puff = 0; Puff < 6; ++Puff)
    {
        const int32 I = Claim(EKind::Dust, FMath::FRandRange(.3f, .75f));
        if (I == INDEX_NONE) return;
        Pieces[I].Position = Point + Normal*2;
        Pieces[I].Velocity = (Normal*1.4 + FMath::VRand()*.75) * FMath::FRandRange(30., 130.);
        Pieces[I].Color = Dust;
        Pieces[I].Size = bMark ? FMath::FRandRange(9., 20.) : FMath::FRandRange(5., 10.);
    }
    const int32 Hole = bMark ? Claim(EKind::Hole, 45.f) : INDEX_NONE;
    if (Hole == INDEX_NONE) return;
    Pieces[Hole].Position = Point + Normal*.4;
    Pieces[Hole].Axis = Normal;
    Pieces[Hole].Size = FMath::FRandRange(5., 7.);
}

void USurvivalShotEffects::Advance(float Seconds, const FVector& Camera, float Ambient)
{
    for (int32 I = 0; I < Pieces.Num(); ++I)
    {
        FPiece& Piece = Pieces[I];
        if (Piece.Life <= 0) continue;
        UStaticMeshComponent* Mesh = Meshes[I];
        const float T = Piece.Age / Piece.Life;
        Piece.Age += Seconds;
        if (T >= 1)
        {
            Piece.Life = 0;
            Mesh->SetVisibility(false);
            continue;
        }
        switch (Piece.Kind)
        {
            case EKind::Tracer:
            {
                const double Length = FMath::Min(TracerLength, Piece.Size * .7);
                const FVector Centre = Piece.Position + Piece.Axis * FMath::Lerp(Length*.5, Piece.Size - Length*.5, double(T));
                Mesh->SetWorldLocationAndRotation(Centre, FRotationMatrix::MakeFromXZ(Piece.Axis, Camera - Centre).Rotator());
                Mesh->SetWorldScale3D({Length/100, .035, 1});
                SurvivalVisual::Glow(Mesh, FLinearColor(14.f, 7.5f, 2.2f, .9f));
                break;
            }
            case EKind::Casing:
            {
                if (!Piece.bLanded) Piece.Velocity.Z -= 980 * Seconds;
                Piece.Position += Piece.Velocity * Seconds;
                if (Piece.Position.Z < Piece.Floor)
                {
                    Piece.Position.Z = Piece.Floor;
                    if (Piece.Velocity.Z < -120)
                    {
                        if (!Piece.bLanded) SurvivalAudio::Play(this, SurvivalAudio::ECue::Casing, Piece.Position, .22f);
                        Piece.Velocity *= FVector(.45, .45, -.3);
                    }
                    else
                    {
                        Piece.Velocity = FVector::ZeroVector;
                        Piece.bLanded = true;
                    }
                }
                const double Spin = Piece.bLanded ? 0 : 1400. * Seconds;
                Mesh->SetWorldLocation(Piece.Position);
                Mesh->AddWorldRotation(FQuat(Piece.Axis, FMath::DegreesToRadians(Spin)));
                Mesh->SetWorldScale3D(FVector(.009, .009, .042*Piece.Size));
                Mesh->SetVisibility(true);
                break;
            }
            case EKind::Dust:
            {
                Piece.Velocity *= FMath::Exp(-5.f * Seconds);
                Piece.Position += Piece.Velocity * Seconds;
                FLinearColor Tint = Piece.Color * FMath::Lerp(.04f, 1.f, Ambient);
                Tint.A = .55f * FMath::Square(1 - T);
                Mesh->SetWorldLocationAndRotation(Piece.Position, FRotationMatrix::MakeFromZ(Camera - Piece.Position).Rotator());
                Mesh->SetWorldScale3D(FVector(Piece.Size * (1 + 2.2*T) / 100));
                SurvivalVisual::Glow(Mesh, Tint);
                break;
            }
            case EKind::Hole:
                Mesh->SetWorldLocationAndRotation(Piece.Position, FRotationMatrix::MakeFromZ(Piece.Axis).Rotator());
                Mesh->SetWorldScale3D(FVector(Piece.Size / 100));
                SurvivalVisual::Glow(Mesh, FLinearColor(.006f, .005f, .004f, .95f * FMath::Min(1.f, (1 - T)*6)));
                break;
        }
    }
}
