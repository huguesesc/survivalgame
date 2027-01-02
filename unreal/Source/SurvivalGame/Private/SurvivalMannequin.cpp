#include "SurvivalMannequin.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "ReferenceSkeleton.h"
#include "SurvivalFigure.h"
#include "SurvivalGameModule.h"

namespace
{
// Missing optional content is normal. Check the package first to keep the log clean.
bool Exists(const FString& Path) { return FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)); }

template<class T>
T* Optional(const FString& Path) { return Exists(Path) ? LoadObject<T>(nullptr, *Path) : nullptr; }

// The mesh faces +Y, so the component sits at yaw -90. Converts actor axes to mesh axes.
FVector ToMesh(const FVector& Actor) { return FVector(-Actor.Y, Actor.X, Actor.Z); }
const FRotator MeshFacing(0, -90, 0);

/** Edits a component-space pose in place. */
struct FRig
{
    TArray<FTransform>& Bones;
    const FReferenceSkeleton& Skeleton;

    FVector At(int32 Bone) const { return Bones[Bone].GetLocation(); }

    template<class F>
    void Descend(int32 Root, F&& Edit)
    {
        TBitArray<> Below(false, Bones.Num());
        for (int32 I = Root; I < Bones.Num(); ++I) // Parents always precede children.
        {
            const int32 Parent = Skeleton.GetParentIndex(I);
            if (I != Root && (Parent == INDEX_NONE || !Below[Parent])) continue;
            Below[I] = true;
            Edit(Bones[I]);
        }
    }

    void Turn(int32 Root, const FQuat& Delta)
    {
        const FVector Pivot = At(Root);
        Descend(Root, [&](FTransform& Bone)
        {
            Bone.SetLocation(Pivot + Delta.RotateVector(Bone.GetLocation() - Pivot));
            Bone.SetRotation((Delta * Bone.GetRotation()).GetNormalized());
        });
    }

    void Shift(int32 Root, const FVector& Offset)
    {
        Descend(Root, [&](FTransform& Bone) { Bone.AddToTranslation(Offset); });
    }

    void TwoBone(const int32 (&Limb)[3], const FVector& Goal, const FVector& Pole)
    {
        const FVector Root = At(Limb[0]);
        const double Upper = FVector::Dist(Root, At(Limb[1]));
        const double Lower = FVector::Dist(At(Limb[1]), At(Limb[2]));
        if (Upper < 1 || Lower < 1) return;
        const FVector Direction = (Goal - Root).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
        const double Length = FMath::Clamp(FVector::Dist(Goal, Root), FMath::Abs(Upper - Lower) + 1, Upper + Lower - .5);
        const double Cosine = FMath::Clamp((Upper*Upper + Length*Length - Lower*Lower) / (2*Upper*Length), -1., 1.);
        const FVector Bend = FVector::VectorPlaneProject(Pole, Direction).GetSafeNormal();
        const FVector Joint = Root + Direction*(Upper*Cosine) + Bend*(Upper*FMath::Sqrt(1 - Cosine*Cosine));
        Turn(Limb[0], FQuat::FindBetweenVectors(At(Limb[1]) - Root, Joint - Root));
        Turn(Limb[1], FQuat::FindBetweenVectors(At(Limb[2]) - At(Limb[1]), Root + Direction*Length - At(Limb[1])));
    }
};
}

bool USurvivalMannequin::Load(bool bQuinn, bool bStill)
{
    for (const TCHAR* Folder : {TEXT("/Game/Characters/Mannequins"), TEXT("/Game/ExternalAssets/Mannequins"),
                                TEXT("/Game/ExternalAssets/Characters/Mannequins"), TEXT("/Game/Mannequins")})
        for (const bool bSecondChoice : {false, true})
        {
            const FString Root(Folder);
            const FString Name = bQuinn != bSecondChoice ? TEXT("Quinn") : TEXT("Manny");
            auto* Asset = Optional<USkeletalMesh>(Root / FString::Printf(TEXT("Meshes/SKM_%s.SKM_%s"), *Name, *Name));
            if (!Asset || !Asset->GetSkeleton()) continue;
            SetSkeletalMeshAsset(Asset);
            SetRelativeRotation(MeshFacing);
            SetCollisionEnabled(ECollisionEnabled::NoCollision);
            if (!GetPhysicsAsset())
                if (auto* Body = Optional<UPhysicsAsset>(Root / TEXT("Rigs/PA_Mannequin.PA_Mannequin"))) SetPhysicsAsset(Body);

            Clips.Reset();
            for (const TCHAR* Clip : {TEXT("MM_Idle"), TEXT("MM_Walk_Fwd"), TEXT("MM_Run_Fwd"), TEXT("MM_Fall_Loop")})
            {
                UAnimSequence* Found = nullptr;
                for (const TCHAR* Sub : {TEXT("Animations"), TEXT("Animations/Manny")})
                    if (!Found) Found = Optional<UAnimSequence>(Root / Sub / FString::Printf(TEXT("%s.%s"), Clip, Clip));
                Clips.Add(Found);
            }
            UClass* Blueprint = nullptr;
            for (const FString& Body : {Name, FString(TEXT("Manny"))})
            {
                const FString Path = Root / FString::Printf(TEXT("Animations/ABP_%s.ABP_%s_C"), *Body, *Body);
                if (!Blueprint && Exists(Path)) Blueprint = StaticLoadClass(UAnimInstance::StaticClass(), nullptr, *Path);
            }
            if (Blueprint && !(bStill && Clips[0]))
            {
                SetAnimInstanceClass(Blueprint);
                Clips.Reset();
            }
            else Locomote(0, false);
            UE_LOG(LogSurvival, Log, TEXT("%s uses SKM_%s, %s"), *GetNameSafe(GetOwner()), *Name,
                   Clips.IsEmpty() ? TEXT("animation Blueprint") : TEXT("single clips"));
            CacheBones();
            return true;
        }
    return false;
}

void USurvivalMannequin::Locomote(double Speed, bool bFalling)
{
    if (Clips.Num() < 4) return;
    const int32 Wanted = bFalling ? 3 : Speed > 300 ? 2 : Speed > 10 ? 1 : 0;
    if (Wanted == Playing || !Clips[Wanted]) return;
    Playing = Wanted;
    PlayAnimation(Clips[Wanted], true);
}

void USurvivalMannequin::CacheBones()
{
    const FReferenceSkeleton& Skeleton = GetSkeletalMeshAsset()->GetRefSkeleton();
    bSolvable = true;
    const auto Find = [&](const FString& Name)
    {
        const int32 Index = Skeleton.FindBoneIndex(FName(*Name));
        bSolvable &= Index != INDEX_NONE;
        return Index;
    };
    Pelvis = Find(TEXT("pelvis"));
    Spine = Find(TEXT("spine_02"));
    Neck = Find(TEXT("neck_01"));
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const FString End = Side ? TEXT("_r") : TEXT("_l");
        int32 Slot = 0;
        for (const TCHAR* Bone : {TEXT("upperarm"), TEXT("lowerarm"), TEXT("hand")}) Arms[Side][Slot++] = Find(Bone + End);
        Slot = 0;
        for (const TCHAR* Bone : {TEXT("thigh"), TEXT("calf"), TEXT("foot")}) Legs[Side][Slot++] = Find(Bone + End);
        Slot = 0;
        for (const TCHAR* Bone : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
        {
            for (int32 Joint = 0; Joint < 3; ++Joint)
                Fingers[Side][Slot][Joint] = Find(FString::Printf(TEXT("%s_%02d%s"), Bone, Joint + 1, *End));
            ++Slot;
        }
    }
    if (!bSolvable) UE_LOG(LogSurvival, Warning, TEXT("Unexpected mannequin skeleton. Weapon hold and stoop are off."));
}

void USurvivalMannequin::FinalizeBoneTransform()
{
    // The freshly evaluated pose is still in the editable buffer. The parent publishes it.
    auto& Bones = GetEditableComponentSpaceTransforms();
    const auto* Asset = GetSkeletalMeshAsset();
    if (bSolvable && !bLimp && Asset && Bones.Num() == Asset->GetRefSkeleton().GetNum())
    {
        FRig Rig{Bones, Asset->GetRefSkeleton()};
        if (Pose.CrouchCm > .1f)
        {
            FVector Feet[2];
            FQuat Soles[2];
            for (int32 Side = 0; Side < 2; ++Side)
            {
                Feet[Side] = Rig.At(Legs[Side][2]);
                Soles[Side] = Bones[Legs[Side][2]].GetRotation();
            }
            Rig.Shift(Pelvis, FVector(0, 0, -Pose.CrouchCm));
            for (int32 Side = 0; Side < 2; ++Side)
            {
                Rig.TwoBone(Legs[Side], Feet[Side], ToMesh({1, Side ? .25 : -.25, 0}));
                Rig.Turn(Legs[Side][2], Soles[Side] * Bones[Legs[Side][2]].GetRotation().Inverse());
            }
        }
        if (Pose.StoopDegrees != 0)
        {
            const FVector Right = ToMesh(FVector::RightVector);
            const double Angle = FMath::DegreesToRadians(Pose.StoopDegrees);
            Rig.Turn(Spine, FQuat(Right, Angle));
            Rig.Turn(Neck, FQuat(Right, -.6 * Angle)); // Keep looking ahead.
        }
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const double Out = Side ? 1 : -1;
            if (Pose.Reach > .01f)
            {
                const FVector Front = Rig.At(Arms[Side][0]) + ToMesh({46, -4*Out, Side ? 2. : -7.});
                Rig.TwoBone(Arms[Side], FMath::Lerp(Rig.At(Arms[Side][2]), Front, double(Pose.Reach)), ToMesh({-.2, .5*Out, -1}));
            }
            if (!Pose.bHold) continue;
            const FTransform Grip = Pose.Grips[Side].GetRelativeTransform(GetComponentTransform());
            const int32 Hand = Arms[Side][2];
            Rig.TwoBone(Arms[Side], Grip.GetLocation(), ToMesh({-.35, .55*Out, -1}));
            const auto& Digits = Fingers[Side];
            const FQuat Current = FRotationMatrix::MakeFromXZ(Rig.At(Digits[1][0]) - Rig.At(Hand),
                                                              Rig.At(Digits[0][0]) - Rig.At(Digits[3][0])).ToQuat();
            Rig.Turn(Hand, Grip.GetRotation() * Current.Inverse());
            // Close the fingers toward the palm, which lies on opposite sides of the two hands.
            const FQuat Curl(Grip.GetUnitAxis(EAxis::Z), FMath::DegreesToRadians(Side ? -42. : 42.));
            for (const auto& Digit : Digits)
                for (const int32 Joint : Digit) Rig.Turn(Joint, Curl);
        }
    }
    Super::FinalizeBoneTransform();
}

UStaticMeshComponent* USurvivalMannequin::Wear(const TCHAR* Bone, FVector Offset, FVector Size, FLinearColor Color,
                                                const TCHAR* Shape, FRotator Rotation)
{
    const FReferenceSkeleton& Skeleton = GetSkeletalMeshAsset()->GetRefSkeleton();
    const FName Name(Bone);
    int32 Index = Skeleton.FindBoneIndex(Name);
    if (Index == INDEX_NONE) return nullptr;
    // Author offsets in actor axes on the standing reference pose, independent of each bone's own axes.
    const auto& Local = Skeleton.GetRefBonePose();
    FTransform Joint = Local[Index];
    while ((Index = Skeleton.GetParentIndex(Index)) != INDEX_NONE) Joint *= Local[Index];
    const FTransform Facing(MeshFacing);
    const FTransform Wanted(Rotation, Facing.TransformPosition(Joint.GetLocation()) + Offset, Size / 100.);
    auto* Piece = SurvivalVisual::Part(this, FVector::ZeroVector, Size, Color, Shape, FRotator::ZeroRotator, .88f, 0.f);
    Piece->AttachToComponent(this, FAttachmentTransformRules::KeepRelativeTransform, Name);
    Piece->SetCastHiddenShadow(true); // Match the body in first person.
    Piece->SetRelativeTransform(Wanted.GetRelativeTransform(Facing).GetRelativeTransform(Joint));
    return Piece;
}

TArray<UStaticMeshComponent*> USurvivalMannequin::Dress(bool bInfected, uint32 Seed)
{
    using SurvivalVisual::FromHexSRGB;
    static const TCHAR* Jackets[] = {TEXT("3A3B38"), TEXT("4A4334"), TEXT("3E464C"), TEXT("454736")};
    static const TCHAR* Trousers[] = {TEXT("2A2B2A"), TEXT("3B342B"), TEXT("2D3338")};
    const FLinearColor Jacket = FromHexSRGB(bInfected ? Jackets[Seed % 4] : TEXT("6B7156"));
    const FLinearColor Legwear = FromHexSRGB(bInfected ? Trousers[Seed / 4 % 3] : TEXT("4A5157"));
    for (int32 Slot = 0; Slot < GetNumMaterials(); ++Slot)
        SurvivalVisual::PaintSlot(this, Slot, Slot % 2 ? Legwear : Jacket, .9f, 0.f);

    const TCHAR* Cube = TEXT("Cube");
    const TCHAR* Ball = TEXT("Sphere");
    const TCHAR* Tube = TEXT("Cylinder");
    const FLinearColor Dark = FromHexSRGB(TEXT("3A3E42")), Leather = FromHexSRGB(TEXT("6B543D"));
    TArray<UStaticMeshComponent*> Worn;
    if (bInfected)
    {
        const FLinearColor Grime = Jacket * .6f;
        Worn.Add(Wear(TEXT("head"), {-1,0,11}, {21,18,14}, FromHexSRGB(Seed & 1 ? TEXT("26221D") : TEXT("332D26")), Ball));
        // The head shares a material slot with the trousers, so the pale face is its own piece.
        Worn.Add(Wear(TEXT("head"), {4,0,6}, {19,16.5,20}, FromHexSRGB(TEXT("8A8C78")), Ball));
        Worn.Add(Wear(TEXT("neck_01"), {1,0,2}, {19,22,11}, Grime, Ball));
        Worn.Add(Wear(TEXT("spine_04"), {0,0,2}, {28,36,38}, Jacket * .9f, Ball));
        Worn.Add(Wear(TEXT("pelvis"), {0,0,2}, {27,35,13}, Grime, Tube));
        if (Seed & 2) Worn.Add(Wear(TEXT("spine_04"), {-15,3,0}, {12,24,30}, Leather * .7f, Ball));
    }
    else
    {
        const FLinearColor Pack = FromHexSRGB(TEXT("786C52")), Webbing = FromHexSRGB(TEXT("545843"));
        Worn.Add(Wear(TEXT("head"), {1,0,13}, {24,19,13}, Webbing, Ball));
        Worn.Add(Wear(TEXT("head"), {13,0,10}, {11,15,1.4}, Webbing, Cube, FRotator(-9,0,0)));
        Worn.Add(Wear(TEXT("neck_01"), {2,0,1}, {21,23,12}, FromHexSRGB(TEXT("8C7B5C")), Ball));
        Worn.Add(Wear(TEXT("spine_04"), {12,0,0}, {5,27,28}, Webbing, Cube, FRotator(4,0,0)));
        // Slim pack with an outer pocket, two compression straps and a strapped bedroll.
        Worn.Add(Wear(TEXT("spine_04"), {-15,0,3}, {10,25,37}, Pack, Cube));
        Worn.Add(Wear(TEXT("spine_04"), {-21,0,-4}, {3.5,18,17}, Pack * .85f, Cube));
        Worn.Add(Wear(TEXT("spine_04"), {-15,0,25}, {8.5,8.5,25}, Webbing, Tube, FRotator(0,0,90)));
        for (const double Y : {-1., 1.})
        {
            Worn.Add(Wear(TEXT("spine_04"), {-20.2,10.6*Y,3}, {.8,2.2,36}, Webbing, Cube));
            Worn.Add(Wear(TEXT("spine_04"), {-15,7*Y,25}, {9.2,9.2,1.6}, Leather, Tube, FRotator(0,0,90)));
        }
        for (const double Y : {-8.5, 0., 8.5})
            Worn.Add(Wear(TEXT("spine_03"), {16,Y,-1}, {4.5,7,13}, Pack, Cube));
        Worn.Add(Wear(TEXT("pelvis"), {0,0,5}, {29,37,5}, Leather, Tube));
        Worn.Add(Wear(TEXT("thigh_r"), {0,11,-14}, {9,4,18}, Dark, Cube));
        for (const TCHAR* Knee : {TEXT("calf_l"), TEXT("calf_r")})
            Worn.Add(Wear(Knee, {5,0,1}, {8,12,15}, Dark, Ball));
    }
    Worn.Remove(nullptr);
    return Worn;
}
