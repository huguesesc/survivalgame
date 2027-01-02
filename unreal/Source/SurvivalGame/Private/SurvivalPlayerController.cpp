#include "SurvivalPlayerController.h"
#include "Camera/CameraActor.h"
#include "CollisionQueryParams.h"
#include "Engine/Engine.h"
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
    if (bVerifyShots && GEngine) GEngine->Exec(GetWorld(), TEXT("DisableAllScreenMessages"));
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
    }
    constexpr double Warmup = 6.0;
    constexpr double Finish = 16.5;
    const double T = Now - VerifyStart;
    // Count complete intervals only. Capture/readback occurs after the request
    // tick, so discard exactly the next interval before checking pending shots.
    if (PreviousTime >= VerifyStart + Warmup && Now > PreviousTime && T <= Finish)
    {
        ++RawFrameCount;
        RawFrameSeconds += Now - PreviousTime;
        if (!bSkipCaptureFrame) FrameTimes.Add((Now-PreviousTime)*1000);
    }
    bSkipCaptureFrame = false;
    PreviousTime = Now;
    if (T < Warmup) return;

    struct FShot { double Time; const TCHAR* Name; };
    static constexpr FShot Shots[] = {
        {6.5, TEXT("shot_01_3p_village.png")},
        {9.0, TEXT("shot_02_1p_street.png")},
        {11.5, TEXT("shot_03_enemy_hud.png")},
        {13.5, TEXT("shot_04_inventory.png")},
        {15.5, TEXT("shot_05_overview.png")}
    };
    constexpr int32 ShotCount = static_cast<int32>(UE_ARRAY_COUNT(Shots));
    const auto Press = [Live](sc::Action Action)
    {
        (void)Live->button(sc::InputDevice::KeyboardMouse,Action,true);
        (void)Live->button(sc::InputDevice::KeyboardMouse,Action,false);
    };
    if (T >= Finish)
    {
        if (VerifyStage != ShotCount || FScreenshotRequest::IsScreenshotRequested())
            UE_LOG(LogSurvival,Error,TEXT("Incomplete verification capture at %.2f s"),T);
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
            TEXT("\"frame_count\":%d,\"raw_avg_fps\":%.3f,\"excluded_frames\":%d}"),
            Total ? Count*1000./Total : 0.,Quantile(.50),Quantile(.95),Count ? 1000./FrameTimes.Last() : 0.,
            Count,RawFrameSeconds ? RawFrameCount/RawFrameSeconds : 0.,RawFrameCount-Count);
        if (!FFileHelper::SaveStringToFile(Json,*(Dir/TEXT("verify_fps.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            UE_LOG(LogSurvival,Error,TEXT("Failed to write verification metrics"));
        bVerifyShots = false;
        FGenericPlatformMisc::RequestExit(false);
        return;
    }
    if (VerifyStage == ShotCount || FScreenshotRequest::IsScreenshotRequested()) return;
    const FShot& Shot = Shots[VerifyStage];
    if (!bPendingShot)
    {
        if (T < Shot.Time - .5) return;
        if (VerifyStage < 2)
        {
            if ((Live->perspective() == sc::CameraMode::FirstPersonBodycam) == (VerifyStage == 0))
                Press(sc::Action::TogglePerspective);
            if (!VerifyStage)
            {
                Village = Survivor->GetActorLocation();
                // PlayerStart follows the street. The loot is off to its right.
                Street = FRotator(-9,GetControlRotation().Yaw,0);
            }
            SetControlRotation(Street);
        }
        else if (VerifyStage == 2)
        {
            ASurvivalInfectedEnemy* Nearest = nullptr;
            double Best = TNumericLimits<double>::Max();
            for (TActorIterator<ASurvivalInfectedEnemy> It(GetWorld()); It; ++It)
            {
                const double Dist = It->GetDistanceTo(Survivor);
                if (!It->IsDead() && Dist < Best) { Best = Dist; Nearest = *It; }
            }
            bool Positioned = false;
            if (Nearest)
            {
                FCollisionQueryParams Query(SCENE_QUERY_STAT(VerifyPose),false,Survivor);
                Query.AddIgnoredActor(Nearest);
                const FVector Centre = Nearest->GetActorLocation();
                for (int32 I=0; I<16 && !Positioned; ++I)
                {
                    const FVector Point = Centre + Nearest->GetActorForwardVector().RotateAngleAxis(22.5*I,FVector::UpVector)*1400.;
                    FHitResult Ground;
                    if (!GetWorld()->LineTraceSingleByObjectType(Ground,Point+FVector(0,0,350),Point-FVector(0,0,650),
                         FCollisionObjectQueryParams(ECC_WorldStatic),Query) || Ground.ImpactNormal.Z < .75) continue;
                    const FVector Spot = FVector(Ground.ImpactPoint) +
                        FVector(0,0,Survivor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+3);
                    const FVector Eye = Spot+FVector(0,0,73);
                    if (GetWorld()->LineTraceTestByChannel(Eye,Centre,ECC_Visibility,Query)) continue;
                    const FRotator Facing = (Centre + FVector(0,0,26) - Eye).Rotation();
                    Positioned = Survivor->TeleportTo(Spot,FRotator(0,Facing.Yaw,0));
                    if (Positioned) SetControlRotation(Facing);
                }
            }
            if (!Positioned) UE_LOG(LogSurvival,Warning,TEXT("No safe verification pose near a live infected"));
        }
        else if (VerifyStage == 3)
        {
            if (Live->focus() == sc::UiFocus::Gameplay) Press(sc::Action::ToggleInventory);
        }
        else
        {
            if (Live->focus() == sc::UiFocus::Inventory) Press(sc::Action::ToggleInventory);
            if (auto* Display = GetHUD()) Display->bShowHUD = false;
            const FVector Offset = FRotator(0,Street.Yaw,0).Vector()*-1900 + FVector(0,0,3500);
            if (auto* Camera = GetWorld()->SpawnActor<ACameraActor>(Village+Offset,FRotator(-39,Street.Yaw,0)))
                SetViewTarget(Camera);
        }
        bPendingShot = true;
        return;
    }
    if (T < Shot.Time) return;
    FScreenshotRequest::RequestScreenshot(Dir/Shot.Name,VerifyStage != 4,false);
    bSkipCaptureFrame = true;
    ++VerifyStage;
    bPendingShot = false;
}
