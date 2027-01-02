#include "SurvivalHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SurvivalCharacter.h"
#include "SurvivalPilotRules.h"
#include "SurvivalSimulationSubsystem.h"

namespace sc = survival_core;

namespace
{
const FLinearColor SlatePanel(.006f,.008f,.009f,.52f);
const FLinearColor Edge(.75f,.80f,.78f,.13f);
const FLinearColor Ink(.86f,.88f,.85f);
const FLinearColor Soft(.50f,.54f,.53f);
const FLinearColor Accent(.86f,.56f,.20f);
const FLinearColor Aqua(.42f,.64f,.70f);
const FLinearColor Danger(.78f,.10f,.07f);
const FLinearColor Track(.32f,.35f,.34f,.22f);

const TCHAR* WeatherName(sc::WeatherState Weather)
{
    switch (Weather)
    {
        case sc::WeatherState::Overcast: return TEXT("Overcast");
        case sc::WeatherState::Storm:
        case sc::WeatherState::Rain: return TEXT("Rain");
        case sc::WeatherState::Fog: return TEXT("Mist");
        default: return TEXT("Clear");
    }
}

float ReloadFraction(const sc::Session& Session, const sc::WeaponView& Gun)
{
    const auto& Job = Session.weapons.handling();
    const float Stage = static_cast<float>(Gun.progress);
    if (!Job) return 0;
    const float Load = Job->dry ? .75f : 1.f;
    if (Gun.step == sc::HandlingStep::RemoveMagazine) return Load*.4f*Stage;
    if (Gun.step == sc::HandlingStep::InsertMagazine) return Load*(.4f+.6f*Stage);
    if (Gun.step == sc::HandlingStep::ChargeBolt) return .75f+.25f*Stage;
    return Stage;
}
}

void ASurvivalHUD::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Simulation = GetWorld()->GetSubsystem<USurvivalSimulationSubsystem>())
    {
        Simulation->OnNotice.AddUObject(this,&ASurvivalHUD::Notice);
        Simulation->OnSessionRestored.AddUObject(this,&ASurvivalHUD::ForgetPain);
    }
}

void ASurvivalHUD::ForgetPain()
{
    LastHealth = -1;
    Pain = 0;
}

void ASurvivalHUD::Notice(const FString& Message)
{
    if (Notices.Num() == 4) Notices.RemoveAt(0);
    Notices.Emplace(Message,GetWorld()->GetTimeSeconds());
}

void ASurvivalHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GEngine || !PlayerOwner || Canvas->SizeX < 1 || Canvas->SizeY < 1) return;
    const auto* Host = GetWorld()->GetSubsystem<USurvivalSimulationSubsystem>();
    const auto* Live = Host ? Host->Slice() : nullptr;
    const float S = FMath::Min(Canvas->SizeX/1600.f,Canvas->SizeY/900.f);
    const float W = Canvas->SizeX/S, H = Canvas->SizeY/S;
    const float CX = W*.5f, CY = H*.5f;
    const auto Box = [&](float X,float Y,float Width,float Height,FLinearColor Color)
    {
        DrawRect(Color,X*S,Y*S,Width*S,Height*S);
    };
    const auto Panel = [&](float X,float Y,float Width,float Height)
    {
        Box(X,Y,Width,Height,SlatePanel);
        Box(X,Y,Width,1,Edge);
        Box(X,Y+Height-1,Width,1,Edge);
        Box(X,Y+1,1,Height-2,Edge);
        Box(X+Width-1,Y+1,1,Height-2,Edge);
    };
    // Size from measured font metrics for consistent alignment across editor and packaged fonts.
    const auto Text = [&](const FString& Value,float X,float Y,float Height,FLinearColor Color,
                          float Anchor = 0.f,float MaxWidth = 1600.f)
    {
        UFont* Face = Height >= 21 ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
        float TW=0,TH=0;
        GetTextSize(Value,TW,TH,Face,1.f);
        if (TW <= 0 || TH <= 0) return;
        const float Size = FMath::Min(Height/TH,MaxWidth/TW);
        DrawText(Value,Color,FMath::RoundToFloat((X-Anchor*Size*TW)*S),FMath::RoundToFloat(Y*S),Face,Size*S);
    };
    if (!Live)
    {
        Text(TEXT("Waiting for survival session"),CX,CY,22,Ink,.5f);
        return;
    }
    const auto& Session = Live->session();
    const auto Hud = Live->hud();
    const bool Pad = Hud.glyphs == sc::InputDevice::Gamepad;
    if (Host->IsDead())
    {
        Box(0,0,W,H,{.048f,.001f,.004f,.73f});
        for (int32 I=0; I<30; ++I)
        {
            const float At = I*4.f;
            const FLinearColor Red(.19f,.004f,.004f,.48f*(1-I/30.f));
            Box(At,At,W-2*At,4,Red);
            Box(At,H-At-4,W-2*At,4,Red);
            Box(At,At,4,H-2*At,Red);
            Box(W-At-4,At,4,H-2*At,Red);
        }
        Text(TEXT("YOU DIED"),CX,CY-72,70,Ink,.5f);
        Box(CX-34,CY+15,68,3,Danger);
        Text(Pad ? TEXT("Tap [Y] to respawn at Gémenos") : TEXT("Press [R] or [Enter] to respawn at Gémenos"),
             CX,CY+43,23,Ink,.5f);
        return;
    }

    const double Hp = SurvivalPilot::Health(Session);
    const float Step = GetWorld()->GetDeltaSeconds();
    // Only the player's own sudden loss. Slow bleeding stays on the health bar.
    if (LastHealth >= 0 && LastHealth-Hp > 2) Pain = 1;
    LastHealth = Hp;
    Pain = FMath::Max(0.f,Pain-Step*1.9f);
    if (Pain > 0)
        for (int32 I=0; I<18; ++I)
        {
            const float At = I*7.f;
            const FLinearColor Red(.24f,.008f,.006f,.42f*Pain*FMath::Square(1-I/18.f));
            Box(At,At,W-2*At,7,Red);
            Box(At,H-At-7,W-2*At,7,Red);
            Box(At,At+7,7,H-2*At-14,Red);
            Box(W-At-7,At+7,7,H-2*At-14,Red);
        }

    // Pilot coordinates are +X east and -Y north.
    const float Yaw = static_cast<float>(FRotator::ClampAxis(PlayerOwner->GetControlRotation().Yaw + 90.));
    const auto& Sim = Session.simulation;
    const int32 Minutes = static_cast<int32>(Sim.clock().hour()*60.);
    Panel(CX-250,18,500,36);
    constexpr const TCHAR* Points[] = {TEXT("N"),TEXT("NE"),TEXT("E"),TEXT("SE"),TEXT("S"),TEXT("SW"),TEXT("W"),TEXT("NW")};
    const int32 Bearing = FMath::RoundToInt(Yaw/5.f);
    for (int32 I=Bearing-17; I<=Bearing+17; ++I)
    {
        const float X = CX+(I*5-Yaw)*2.75f;
        const int32 Tick = (I+72)%72;
        const float Fade = FMath::Clamp((250.f-FMath::Abs(X-CX))/70.f,0.f,1.f); // Dissolve toward both ends.
        if (Fade <= 0) continue;
        if (Tick%9 == 0)
        {
            const bool bCardinal = Tick%18 == 0;
            const FLinearColor Shade = Tick == 0 ? Accent : bCardinal ? Ink : Soft;
            Text(Points[Tick/9],X,bCardinal ? 25.f : 27.f,bCardinal ? 17.f : 13.f,Shade.CopyWithNewOpacity(Fade),.5f);
        }
        else
        {
            const float Long = Tick%3 ? 5.f : 10.f;
            Box(X,47-Long,1,Long,Soft.CopyWithNewOpacity(.75f*Fade));
        }
    }
    Box(CX-1,18,2,6,Accent);
    Box(CX-1,48,2,6,Accent);
    Text(FString::Printf(TEXT("Gémenos  ·  Provence  ·  %02d:%02d  ·  %s"),Minutes/60,Minutes%60,
                         WeatherName(Sim.weather())),CX,61,14,Ink.CopyWithNewOpacity(.8f),.5f,500);

    const float Base = H-146;
    Panel(28,Base,232,104);
    const auto Bar = [&](int32 Index,const TCHAR* Name,double Amount,FLinearColor Color)
    {
        const float Y = Base+11+Index*22;
        const float Part = static_cast<float>(FMath::Clamp(Amount/100.,0.,1.));
        const FLinearColor Shade = Part < .2f ? Danger : Part < .45f ? Accent : Color;
        Box(40,Y+2,3,11,Shade);
        Text(Name,50,Y+1,13,Part < .45f ? Shade : Soft);
        Box(100,Y+5,114,5,Track);
        Box(100,Y+5,114*Part,5,Shade);
        Box(100,Y+4,114,1,Edge);
        Box(100,Y+10,114,1,Edge);
        Text(FString::FromInt(FMath::CeilToInt(static_cast<float>(Amount))),250,Y+1,13,Ink,1);
    };
    Bar(0,TEXT("HP"),Hp,{.66f,.70f,.66f});
    Bar(1,TEXT("STAM"),Host->Stamina(),{.62f,.66f,.52f});
    Bar(2,TEXT("FOOD"),100*(1-Session.physiology.inspect().hunger),{.58f,.50f,.36f});
    Bar(3,TEXT("WATER"),100*(1-Session.physiology.inspect().thirst),Aqua);
    if (Hud.health.bleeding)
    {
        Panel(28,Base-32,232,26);
        Box(28,Base-32,3,26,Danger);
        Text(Pad ? TEXT("BLEEDING   Hold [Y]") : TEXT("BLEEDING   [H] Bandage"),41,Base-26,14,Ink);
    }
    Text(Pad ? TEXT("[A] Jump   Hold [A] View   [X] Search   [Y] Reload   Hold [Y] Heal   [Menu] Pack") :
         TEXT("[P] View   [Tab] Pack   [F] Search   [L] Light   [R] Reload   [H] Heal   [X] Weapon   [F5] Save   [F9] Load"),
         29,H-29,12,Soft.CopyWithNewOpacity(.62f),0,760);

    const auto Gun = Live->weapon();
    const auto& Gear = Session.inventory.physical();
    const bool Rifle = Gun.definition == "carbine";
    int32 Reserve = 0;
    for (const auto& [Id,Item] : Gear.items)
    {
        if (Item.definition == (Rifle ? "ammo_556x45" : "ammo") &&
            sc::contains(Gear,sc::slice_rig,Item.location) &&
            Gear.containers.at(Item.location).kind != sc::ContainerKind::Pouch)
            Reserve += static_cast<int32>(Item.count);
    }
    const float X0 = W-260, Y0 = H-146;
    Panel(X0,Y0,232,104);
    Text(Rifle ? TEXT("CARBINE") : TEXT("SIDEARM"),X0+13,Y0+11,15,Ink);
    Text(Rifle ? TEXT("5.56x45") : TEXT("9x19"),X0+92,Y0+12,13,Soft);
    const bool First = Live->perspective() == sc::CameraMode::FirstPersonBodycam;
    Box(X0+191,Y0+9,29,18,Track);
    Text(First ? TEXT("1P") : TEXT("3P"),X0+205.5f,Y0+12,13,Ink,.5f);
    Text(FString::FromInt(static_cast<int32>(Gun.rounds)),X0+12,Y0+31,42,Gun.rounds ? Ink : Danger);
    Text(FString::Printf(TEXT("/ %d"),Reserve),X0+72,Y0+48,20,Soft,0,90);
    const bool Lit = Sim.actor()->flashlight;
    Box(X0+177,Y0+56,6,6,Lit ? Accent : Track);
    Text(TEXT("LIGHT"),X0+219,Y0+53,12,Lit ? Ink : Soft,1);
    const bool Busy = Gun.step != sc::HandlingStep::None;
    const float Wear = static_cast<float>(FMath::Clamp(Gun.condition,0.,1.));
    Box(X0+13,Y0+80,206,2,Track);
    Box(X0+13,Y0+80,206*(Busy ? ReloadFraction(Session,Gun) : Wear),2,Busy ? Accent : Wear < .35f ? Danger : Soft);
    FString Status = FString::Printf(TEXT("COND %d%%"),FMath::RoundToInt(Wear*100));
    if (Busy) Status = Gun.state.jam == sc::Jam::None ? TEXT("RELOADING") : TEXT("CLEARING");
    else if (Gun.state.jam != sc::Jam::None) Status = Pad ? TEXT("[Y] CLEAR JAM") : TEXT("[R] CLEAR JAM");
    else if (!Gun.rounds) Status = Pad ? TEXT("[Y] RELOAD") : TEXT("[R] RELOAD");
    Text(Status,X0+13,Y0+86,11,Busy || !Gun.rounds || Gun.state.jam != sc::Jam::None ? Accent : Soft,0,160);

    if (Live->focus() == sc::UiFocus::Gameplay)
    {
        // Shows where the weapon points and how steady it is. Never what a shot did (D-008).
        const auto* Survivor = Cast<ASurvivalCharacter>(PlayerOwner->GetPawn());
        const float Alpha = Survivor ? .8f*FMath::Square(1.f-Survivor->AimAlpha()) : .8f;
        Gap = FMath::FInterpTo(Gap,5.f + 15.f*(Survivor ? Survivor->Unsteadiness() : 0.f),Step,14.f);
        if (Alpha > .02f)
        {
            const FLinearColor Mark = Ink.CopyWithNewOpacity(Alpha), Rim(0,0,0,.35f*Alpha);
            const auto Dash = [&](float X,float Y,float Width,float Height)
            {
                Box(X-1,Y-1,Width+2,Height+2,Rim);
                Box(X,Y,Width,Height,Mark);
            };
            Dash(CX-Gap-6,CY-.75f,6,1.5f);
            Dash(CX+Gap,CY-.75f,6,1.5f);
            Dash(CX-.75f,CY+Gap,1.5f,6);
            Dash(CX-.75f,CY-.75f,1.5f,1.5f);
        }
        const FString Hint = Host->Prompt();
        if (!Hint.IsEmpty())
        {
            Panel(CX-150,CY+72,300,32);
            const FString Key = Hint == TEXT("Empty") ? TEXT("") : Pad ? TEXT("[X]   ") : TEXT("[F]   ");
            Text(Key+Hint,CX,CY+80,16,Ink,.5f,280);
        }
    }
    else
    {
        Box(0,0,W,H,{.003f,.004f,.005f,.5f});
        const float Left = CX-320, Top = CY-268;
        Box(Left,Top,640,536,{.006f,.008f,.009f,.66f});
        Panel(Left,Top,640,536);
        Box(Left,Top,640,2,Accent);
        Text(TEXT("FIELD PACK"),Left+28,Top+22,24,Ink);
        const auto Load = Session.inventory.load(sc::slice_rig);
        const float Kilos = Load ? static_cast<float>(Load->weight_grams)/1000.f : 0.f;
        Text(FString::Printf(TEXT("%.1f / 45 kg"),Kilos),Left+612,Top+25,16,Ink,1);
        Box(Left+452,Top+46,160,3,Track);
        Box(Left+452,Top+46,160*FMath::Clamp(Kilos/45.f,0.f,1.f),3,Kilos > 36 ? Accent : Soft);
        Text(TEXT("CARRIED"),Left+28,Top+74,12,Soft);
        Text(TEXT("QTY"),Left+470,Top+74,12,Soft,1);
        Text(TEXT("WEIGHT"),Left+612,Top+74,12,Soft,1);
        constexpr const char* Keys[] = {"cooked_food","water","bandage","medkit","cloth","ammo","ammo_556x45","sidearm","carbine"};
        constexpr const TCHAR* Labels[] = {TEXT("Rations"),TEXT("Water"),TEXT("Bandages"),TEXT("Medkits"),TEXT("Cloth"),
            TEXT("9 mm rounds"),TEXT("5.56 mm rounds"),TEXT("Sidearm"),TEXT("Carbine")};
        for (int32 I=0; I<UE_ARRAY_COUNT(Keys); ++I)
        {
            int32 Quantity = 0;
            int32 Grams = 0;
            const float Y = Top+94+I*34;
            for (const auto& [Id,Item] : Gear.items)
                if (Item.definition == Keys[I] && sc::contains(Gear,sc::slice_rig,Item.location))
                {
                    Quantity += static_cast<int32>(Item.count);
                    Grams += static_cast<int32>(Item.count*Gear.definitions.at(Item.definition).weight_grams);
                }
            const bool Equipped = Gun.definition == Keys[I];
            const auto Shade = Quantity ? Ink : Soft.CopyWithNewOpacity(.55f);
            if (I%2 == 0) Box(Left+20,Y,600,34,{.5f,.55f,.53f,.045f});
            if (Equipped) Box(Left+20,Y,2,34,Accent);
            Text(Labels[I],Left+32,Y+9,16,Shade);
            if (Equipped) Text(TEXT("IN HAND"),Left+230,Y+11,12,Accent);
            Text(FString::FromInt(Quantity),Left+470,Y+9,16,Shade,1);
            Text(FString::Printf(TEXT("%.2f kg"),Grams*.001),Left+612,Y+9,16,Shade,1);
        }
        Box(Left+28,Top+416,584,1,Edge);
        Text(TEXT("FIELD ACTIONS"),Left+28,Top+428,12,Soft);
        Text(Pad ? TEXT("[Up] Eat    [Right] Drink    [Down] Treat    [Left] Craft bandage") :
             TEXT("[1] Eat food      [2] Drink water      [3] Treat wounds      [4] Craft bandage"),
             Left+28,Top+448,15,Accent,0,584);
        Text(TEXT("A bandage needs 2 cloth. Ammo totals include loaded rounds."),Left+28,Top+474,13,Soft,0,584);
        Text(Pad ? TEXT("Hold [Left] Cycle weapon   [Menu] Close") : TEXT("[X] Cycle weapon   [Tab] Close"),
             Left+612,Top+505,13,Ink,1);
    }

    const double Now = GetWorld()->GetTimeSeconds();
    Notices.RemoveAll([Now](const auto& Entry){return Now-Entry.Value >= 3.5;});
    for (int32 I=0; I<Notices.Num(); ++I)
    {
        const float Alpha = FMath::Clamp(static_cast<float>((3.5+Notices[I].Value-Now)*2),0.f,1.f);
        const float Y = 22+I*36;
        Box(W-348,Y,320,30,SlatePanel.CopyWithNewOpacity(.6f*Alpha));
        Box(W-348,Y,2,30,Accent.CopyWithNewOpacity(Alpha));
        Text(Notices[I].Key,W-336,Y+8,14,Ink.CopyWithNewOpacity(Alpha),0,300);
    }
}
