#include "SurvivalPlayerController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SurvivalGameModule.h"
#include "SurvivalInfectedEnemy.h"
#include "SurvivalInteractableActors.h"
#include "UnrealClient.h"
#include "Engine/LocalPlayer.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "SurvivalBodycamComponent.h"
#include "SurvivalCharacter.h"
#include "SurvivalInventoryViewModel.h"
#include "SurvivalSimulationSubsystem.h"

namespace sc = survival_core;

namespace
{
sc::InputDevice SourceDevice(bool bGamepad)
{
    return bGamepad ? sc::InputDevice::Gamepad : sc::InputDevice::KeyboardMouse;
}
}

USurvivalSimulationSubsystem* ASurvivalPlayerController::Host() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetSubsystem<USurvivalSimulationSubsystem>() : nullptr;
}

sc::SliceCoordinator* ASurvivalPlayerController::Slice() const
{
    if (!IsLocalController()) return nullptr;
    const auto* Simulation = Host();
    return Simulation ? Simulation->Slice() : nullptr;
}

void ASurvivalPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    bVerifyShots = FParse::Param(FCommandLine::Get(),TEXT("AutoVerifyShots"));
    if (bVerifyShots)
    {
        ConsoleCommand(TEXT("DisableAllScreenMessages"));
        ConsoleCommand(TEXT("r.SetRes 1600x900w"));
    }
    InventoryViewModel = NewObject<USurvivalInventoryViewModel>(this);
    InventoryViewModel->Bind(Host());
    SetInputMode(FInputModeGameOnly());
    auto* Local = GetLocalPlayer();
    auto* Input = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (!Input || !InputConfig) return;
    // Both contexts stay active so either device works at any time (Q040 is still open).
    for (const auto* Set : {&InputConfig->KeyboardMouse, &InputConfig->Gamepad})
        if (Set->Context) Input->AddMappingContext(Set->Context, 0);
}

void ASurvivalPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (!InputConfig) InputConfig = USurvivalInputConfig::CreatePrototype(this);
    auto* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (!ensure(Input)) return;

    // One action asset per device is what identifies the source. Reject shared or mistyped assets.
    TSet<const UInputAction*> Bound;
    auto Accept = [&Bound](const UInputAction* Action, EInputActionValueType Type)
    {
        if (!Action || !ensure(Action->ValueType == Type && !Bound.Contains(Action))) return false;
        Bound.Add(Action);
        return true;
    };
    auto BindSet = [&](const FSurvivalInputSet& Set, bool bGamepad)
    {
        for (const bool bLook : {false, true})
        {
            const UInputAction* Axis = bLook ? Set.Look.Get() : Set.Move.Get();
            if (!Accept(Axis, EInputActionValueType::Axis2D)) continue;
            // Completed delivers the zero that releases vehicle controls.
            for (const auto Event : {ETriggerEvent::Triggered, ETriggerEvent::Completed})
                Input->BindAction(Axis, Event, this, &ASurvivalPlayerController::HandleAxes, bGamepad, bLook);
        }
        for (const auto& Pair : Set.Buttons)
        {
            const UInputAction* Action = Pair.Value.Get();
            if (!Accept(Action, EInputActionValueType::Boolean)) continue;
            // Bind the press edge once, including tap/hold triggers. Do not retrigger on a
            // held F, H or number key when an inventory operation changes focus.
            Input->BindAction(Action,ETriggerEvent::Triggered,this,
                              &ASurvivalPlayerController::HandleButton,bGamepad,Pair.Key,true);
            for (auto Event : {ETriggerEvent::Completed,ETriggerEvent::Canceled})
                Input->BindAction(Action,Event,this,&ASurvivalPlayerController::HandleButton,bGamepad,Pair.Key,false);
        }
        for (const auto& Pair : Set.Pilot)
        {
            const UInputAction* Action = Pair.Value.Get();
            if (!Accept(Action, EInputActionValueType::Boolean)) continue;
            for (auto Event : {ETriggerEvent::Triggered,ETriggerEvent::Completed,ETriggerEvent::Canceled})
                Input->BindAction(Action,Event,this,&ASurvivalPlayerController::HandlePilot,Pair.Key,Event==ETriggerEvent::Triggered);
        }
    };
    BindSet(InputConfig->KeyboardMouse, false);
    BindSet(InputConfig->Gamepad, true);
}

void ASurvivalPlayerController::HandleAxes(const FInputActionValue& Value, bool bGamepad, bool bLook)
{
    auto* Live = Slice();
    if (!Live || Host()->IsDead()) return;
    const FVector2D Raw = Value.Get<FVector2D>();
    const auto Device = SourceDevice(bGamepad);
    const auto Events = Live->axes(Device, bLook, Raw.X, Raw.Y);
    auto* Survivor = GetPawn<ASurvivalCharacter>();
    if (!bLook)
    {
        if (Survivor) Survivor->ApplyMove(FVector2D(Events[0].value, Events[1].value));
        return;
    }
    const sc::LookTuning Tuning{DegreesPerMouseUnit, StickDegreesPerSecond};
    const double Frame = GetWorld()->GetDeltaSeconds();
    const double Yaw = sc::look_degrees(Device, Events[0].value, Frame, Tuning);
    const double Pitch = sc::look_degrees(Device, Events[1].value, Frame, Tuning);
    if (Survivor && Live->input().held(sc::Action::Freelook)) Survivor->GetBodycam()->AddFreelook(Yaw, Pitch);
    // Set degrees directly. AddYawInput would apply the project's legacy input scales.
    else if (!IsLookInputIgnored()) SetControlRotation(GetControlRotation() + FRotator(Pitch, Yaw, 0));
}

void ASurvivalPlayerController::HandleButton(const FInputActionValue&, bool bGamepad,
                                             ESurvivalButton Button, bool bPressed)
{
    auto* Live = Slice();
    if (!Live) return;
    auto* Simulation = Host();
    auto* Survivor = GetPawn<ASurvivalCharacter>();
    const auto Action = ToCoreAction(Button);
    const auto Device = SourceDevice(bGamepad);
    const int32 Key = static_cast<int32>(Button) + (bGamepad ? 256 : 0);
    if (!bPressed)
    {
        HeldButtons.Remove(Key);
        (void)Live->button(Device,Action,false);
        return;
    }
    if (HeldButtons.Contains(Key)) return;
    HeldButtons.Add(Key);
    if (Simulation->IsDead())
    {
        if (Action == sc::Action::Reload) Simulation->Respawn(Survivor);
        return;
    }
    if (Live->focus() == sc::UiFocus::TextEntry) return;
    if (Action >= sc::Action::QuickSlot1 && Action <= sc::Action::QuickSlot4)
    {
        Simulation->QuickAction(1 + static_cast<int32>(Action) - static_cast<int32>(sc::Action::QuickSlot1));
        return;
    }
    if (Action == sc::Action::QuickHeal) { Simulation->QuickAction(3); return; }
    if (Action == sc::Action::SaveSnapshot)
    {
        Simulation->OnNotice.Broadcast(Simulation->SaveSnapshot() ? TEXT("Snapshot saved  [F5]") : TEXT("Save failed"));
        return;
    }
    if (Action == sc::Action::PrimaryAction)
    {
        if (Survivor && Live->focus() == sc::UiFocus::Gameplay) Survivor->Fire(Device);
        return;
    }
    const bool Interact = Action == sc::Action::Interact && Live->focus() == sc::UiFocus::Gameplay;
    if (Interact && Simulation->TryInteraction()) return;
    const auto Offer = Interact ? Live->hud().offer : std::nullopt;
    const auto Result = Live->button(Device,Action,true);
    if (!Result && Action == sc::Action::Reload && Result.error == sc::ErrorCode::NotFound)
        Simulation->OnNotice.Broadcast(TEXT("No reserve ammunition"));
    if (!Offer || !Result) return;
    AActor* Target = Simulation->FindInteractable(Offer->target);
    if (Target && Target->Implements<USurvivalInteractable>())
        ISurvivalInteractable::Execute_PresentInteraction(Target,static_cast<ESurvivalInteractionVerb>(Offer->verb));
}

void ASurvivalPlayerController::HandlePilot(const FInputActionValue&, EPilotCommand Command, bool bPressed)
{
    auto* Survivor = GetPawn<ASurvivalCharacter>();
    if (!bPressed)
    {
        if (Survivor && Command == EPilotCommand::Jump) Survivor->StopJumping();
        HeldCommands.Remove(Command);
        return;
    }
    if (!Survivor || !Slice() || HeldCommands.Contains(Command)) return;
    HeldCommands.Add(Command);
    if (Command == EPilotCommand::Jump) Survivor->Jump();
    if (Command == EPilotCommand::Respawn) Host()->Respawn(Survivor);
    if (Command == EPilotCommand::CycleWeapon) Host()->CycleWeapon();
    if (Command == EPilotCommand::LoadSnapshot)
        Host()->OnNotice.Broadcast(Host()->LoadSnapshot() ? TEXT("Snapshot loaded  [F9]") : TEXT("No valid snapshot"));
}

void ASurvivalPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if (const auto* Live = Slice())
    {
        if (bVerifyShots) VerifyFrame();
        SyncInventory(*Live, DeltaTime);
        SyncPrompt(*Live);
    }
}

void ASurvivalPlayerController::SyncInventory(const sc::SliceCoordinator& Live, float DeltaTime)
{
    if (!InventoryViewModel) return;
    const bool bVisible = Live.focus() != sc::UiFocus::Gameplay;
    const bool bChanged = bVisible != bInventoryVisible;
    RefreshDelay -= DeltaTime;
    if (bVisible && (bChanged || RefreshDelay <= 0))
    {
        InventoryViewModel->Refresh();
        RefreshDelay = 0.1f;
    }
    if (!bChanged) return;
    bInventoryVisible = bVisible;
    SetInputMode(FInputModeGameOnly());
    SetShowMouseCursor(false);
    OnInventoryVisibilityChanged(bVisible);
}

void ASurvivalPlayerController::SyncPrompt(const sc::SliceCoordinator& Live)
{
    const auto Hud = Live.hud();
    const auto Verb = Hud.offer ? static_cast<ESurvivalInteractionVerb>(Hud.offer->verb) : ESurvivalInteractionVerb::None;
    const bool bAvailable = Hud.offer && Hud.offer->availability;
    const bool bGamepadGlyphs = Hud.glyphs == sc::InputDevice::Gamepad;
    const uint8 State = static_cast<uint8>(static_cast<uint8>(Verb) << 2 | (bAvailable ? 2 : 0) | (bGamepadGlyphs ? 1 : 0));
    if (State == PromptState) return;
    PromptState = State;
    OnPromptChanged(Verb, bAvailable, bGamepadGlyphs);
}

namespace
{
struct FVerifyShot { double Time; const TCHAR* Name; };
constexpr FVerifyShot VerifyShots[] = {
    {8.5, TEXT("01_3p_village_spawn.png")},
    {11.5, TEXT("02_1p_weapon_street.png")},
    {14.5, TEXT("03_1p_ads_carbine.png")},
    {18.0, TEXT("04_infected_closeup.png")},
    {22.0, TEXT("05_provence_hills_nature.png")},
    {26.0, TEXT("06_golden_hour_overview.png")}
};
constexpr int32 VerifyShotCount = static_cast<int32>(UE_ARRAY_COUNT(VerifyShots));
constexpr double VerifyWarmup = 6, VerifyFinish = 27.5;
constexpr double StageLead = 1.8;    // Time for TSR, Lumen and texture streaming to settle.
constexpr double InfectedLead = .65; // The subject keeps running until the capture.

bool FindGround(const UWorld* World, const FVector& Near, double Up, double Down, FHitResult& Ground)
{
    return World->LineTraceSingleByObjectType(Ground,Near+FVector(0,0,Up),Near-FVector(0,0,Down),
        FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionQueryParams(SCENE_QUERY_STAT(VerifyGround),false));
}
}

void ASurvivalPlayerController::StageCamera(const FVector& Location, const FRotator& Facing)
{
    if (auto* Display = GetHUD()) Display->bShowHUD = false;
    auto* Camera = GetWorld()->SpawnActor<ACameraActor>(Location,Facing);
    if (!Camera) return;
    Camera->GetCameraComponent()->SetFieldOfView(72.f);
    SetViewTarget(Camera);
}

void ASurvivalPlayerController::StageShot(ASurvivalCharacter& Survivor, sc::SliceCoordinator& Live)
{
    constexpr auto Keys = sc::InputDevice::KeyboardMouse;
    const FVector Ahead = FRotator(0,Street.Yaw,0).Vector();
    const FVector Right = FVector::CrossProduct(FVector::UpVector,Ahead);
    const double Lift = Survivor.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3;
    bInfectedStaged = true; // Only two shots need a subject.
    switch (VerifyStage)
    {
        case 0:
        case 1:
            if (VerifyStage == 0 && !Host()->TakeFirstWeaponCase())
                UE_LOG(LogSurvival,Warning,TEXT("No carbine for the verification shots"));
            if ((Live.perspective() == sc::CameraMode::FirstPersonBodycam) == (VerifyStage == 0))
            {
                (void)Live.button(Keys,sc::Action::TogglePerspective,true);
                (void)Live.button(Keys,sc::Action::TogglePerspective,false);
            }
            SetControlRotation(Street);
            break;
        case 2:
        {
            (void)Live.button(Keys,sc::Action::SecondaryAction,true);
            const FVector Eye = Survivor.GetBodycam()->GetEyeLocation();
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(VerifySight),false,&Survivor);
            for (const double Distance : {1450., 1250., 1650., 1050.})
                for (const double Side : {0., 150., -150.})
                {
                    FHitResult Ground;
                    if (!bInfectedStaged) break;
                    if (!FindGround(GetWorld(),Village+Ahead*Distance+Right*Side,350,650,Ground)) continue;
                    const FVector Spot = FVector(Ground.ImpactPoint)+FVector(0,0,95);
                    if (GetWorld()->LineTraceTestByChannel(Eye,Spot,ECC_Visibility,Query)) continue;
                    SubjectSpot = Spot;
                    SetControlRotation((Spot-Eye).Rotation());
                    bInfectedStaged = false;
                }
            break;
        }
        case 3:
        {
            (void)Live.button(Keys,sc::Action::SecondaryAction,false);
            Host()->CycleWeapon(); // Show the sidearm once.
            const AActor* Crate = nullptr;
            for (TActorIterator<ASurvivalLootContainerActor> It(GetWorld()); It; ++It)
                if (!Crate || FVector::DistSquared(It->GetActorLocation(),Village) < FVector::DistSquared(Crate->GetActorLocation(),Village))
                    Crate = *It;
            if (!Crate) break;
            // Stand in the street with the crates on the right and the subject walking in beside them.
            const FVector Loot = Crate->GetActorLocation();
            FHitResult Ground;
            if (!FindGround(GetWorld(),Loot-Ahead*430-Right*170,350,650,Ground)) break;
            const FVector Stand = FVector(Ground.ImpactPoint)+FVector(0,0,Lift);
            if (!Survivor.TeleportTo(Stand,FRotator(0,Street.Yaw,0))) break;
            SetControlRotation((Loot-Right*75+FVector(0,0,55)-(Stand+FVector(0,0,73))).Rotation());
            if (!FindGround(GetWorld(),Loot+Ahead*230-Right*150,350,650,Ground)) break;
            SubjectSpot = FVector(Ground.ImpactPoint)+FVector(0,0,95);
            bInfectedStaged = false;
            break;
        }
        case 4:
        {
            if (Subject.IsValid()) Subject->SetActorTickEnabled(false); // Spare the unattended survivor.
            // Look for high, steep open ground around the village.
            FHitResult Best;
            double Score = -TNumericLimits<double>::Max();
            for (int32 Ring=0; Ring<5; ++Ring)
                for (int32 I=0; I<24; ++I)
                {
                    FHitResult Ground;
                    const FVector Point = Village+FRotator(0,15*I,0).Vector()*(30000+15000*Ring);
                    if (!FindGround(GetWorld(),Point,80000,60000,Ground) || !Ground.GetActor()) continue;
                    const auto& Labels = Ground.GetActor()->Tags;
                    if (!Labels.Contains(FName(TEXT("surface=rock"))) && !Labels.Contains(FName(TEXT("surface=dirt"))) &&
                        !Labels.Contains(FName(TEXT("surface=grass")))) continue;
                    const double Value = Ground.ImpactPoint.Z + 12000*(1-Ground.ImpactNormal.Z);
                    if (Value > Score) { Score = Value; Best = Ground; }
                }
            if (!Best.GetActor())
            {
                UE_LOG(LogSurvival,Warning,TEXT("No hillside found for the nature shot"));
                break;
            }
            const FVector Slope = Best.ImpactPoint;
            FVector Camera = Slope+(Village-Slope).GetSafeNormal2D()*6000;
            FHitResult Below;
            Camera.Z = (FindGround(GetWorld(),Camera,20000,30000,Below) ? Below.ImpactPoint.Z : Slope.Z)+1300;
            for (int32 Raise=0; Raise<4 && GetWorld()->LineTraceTestByChannel(Camera,Slope+FVector(0,0,300),ECC_Visibility); ++Raise)
                Camera.Z += 900;
            StageCamera(Camera,(Slope+FVector(0,0,300)-Camera).Rotation());
            break;
        }
        default:
        {
            FVector Camera = Village-Ahead*6000;
            FHitResult Below;
            if (FindGround(GetWorld(),Camera,20000,30000,Below)) Camera.Z = FMath::Max<double>(Village.Z,Below.ImpactPoint.Z);
            StageCamera(Camera+FVector(0,0,3000),FRotator(-16,Street.Yaw,0));
        }
    }
}

void ASurvivalPlayerController::StageInfected(ASurvivalCharacter& Survivor)
{
    bInfectedStaged = true;
    if (!Subject.IsValid())
    {
        double Best = TNumericLimits<double>::Max();
        for (TActorIterator<ASurvivalInfectedEnemy> It(GetWorld()); It; ++It)
        {
            const double Distance = It->GetDistanceTo(&Survivor);
            if (!It->IsDead() && Distance < Best) { Best = Distance; Subject = *It; }
        }
    }
    const double Yaw = (Survivor.GetActorLocation()-SubjectSpot).Rotation().Yaw;
    if (!Subject.IsValid() || !Subject->TeleportTo(SubjectSpot,FRotator(0,Yaw,0)))
        UE_LOG(LogSurvival,Warning,TEXT("Could not place an infected for the verification shot"));
}

void ASurvivalPlayerController::FinishVerification(const FString& Folder)
{
    if (VerifyStage != VerifyShotCount || FScreenshotRequest::IsScreenshotRequested())
        UE_LOG(LogSurvival,Error,TEXT("Incomplete verification capture, %d of %d shots"),VerifyStage,VerifyShotCount);
    FrameTimes.Sort();
    const int32 Count = FrameTimes.Num();
    double Total = 0;
    for (const double Ms : FrameTimes) Total += Ms;
    const auto Quantile = [&](double Fraction)
    {
        return Count ? FrameTimes[static_cast<int32>(FMath::CeilToInt(Fraction*Count))-1] : 0.;
    };
    const FString Json = FString::Printf(
        TEXT("{\"avg_fps\":%.3f,\"p50_ms\":%.3f,\"p95_ms\":%.3f,\"min_fps\":%.3f,")
        TEXT("\"min_ms\":%.3f,\"max_ms\":%.3f,")
        TEXT("\"frame_count\":%d,\"raw_avg_fps\":%.3f,\"excluded_frames\":%d,\"shots\":%d}"),
        Total ? Count*1000./Total : 0.,Quantile(.50),Quantile(.95),Count ? 1000./FrameTimes.Last() : 0.,
        Count ? FrameTimes[0] : 0.,Count ? FrameTimes.Last() : 0.,
        Count,RawFrameSeconds ? RawFrameCount/RawFrameSeconds : 0.,RawFrameCount-Count,VerifyStage);
    // verify_fps.json is the earlier name. Existing scripts still read it.
    for (const TCHAR* Name : {TEXT("verify_metrics.json"),TEXT("verify_fps.json")})
        if (!FFileHelper::SaveStringToFile(Json,*(Folder/Name),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            UE_LOG(LogSurvival,Error,TEXT("Failed to write %s"),Name);
    bVerifyShots = false;
    FGenericPlatformMisc::RequestExit(false);
}

void ASurvivalPlayerController::VerifyFrame()
{
    auto* Survivor = GetPawn<ASurvivalCharacter>();
    auto* Live = Slice();
    if (!Survivor || !Live) return;
    const double Now = FPlatformTime::Seconds();
    const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("VerifyShots"));
    if (!VerifyStart)
    {
        VerifyStart = PreviousTime = Now;
        IFileManager::Get().MakeDirectory(*Dir,true);
        Village = Survivor->GetActorLocation();
        Street = FRotator(-5,GetControlRotation().Yaw,0); // PlayerStart follows the street.
    }
    const double T = Now - VerifyStart;
    // Count complete intervals only. Capture/readback occurs after the request
    // tick, so discard exactly the next interval before checking pending shots.
    if (PreviousTime >= VerifyStart + VerifyWarmup && Now > PreviousTime && T <= VerifyFinish)
    {
        ++RawFrameCount;
        RawFrameSeconds += Now - PreviousTime;
        if (!bSkipCaptureFrame) FrameTimes.Add((Now-PreviousTime)*1000);
    }
    bSkipCaptureFrame = false;
    PreviousTime = Now;
    if (T >= VerifyFinish)
    {
        FinishVerification(Dir);
        return;
    }
    if (T < VerifyWarmup || VerifyStage == VerifyShotCount || FScreenshotRequest::IsScreenshotRequested()) return;
    const FVerifyShot& Shot = VerifyShots[VerifyStage];
    if (!bPendingShot)
    {
        if (T < Shot.Time - StageLead) return;
        StageShot(*Survivor,*Live);
        bPendingShot = true;
        return;
    }
    if (!bInfectedStaged && T >= Shot.Time - InfectedLead) StageInfected(*Survivor);
    if (VerifyStage == 2 && bInfectedStaged && Subject.IsValid())
        SetControlRotation((Subject->GetActorLocation()+FVector(0,0,35)-Survivor->GetBodycam()->GetEyeLocation()).Rotation());
    if (T < Shot.Time) return;
    FScreenshotRequest::RequestScreenshot(Dir/Shot.Name,VerifyStage < 4,false);
    bSkipCaptureFrame = true;
    ++VerifyStage;
    bPendingShot = false;
}
