#include "SurvivalHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SurvivalPilotRules.h"
#include "SurvivalSimulationSubsystem.h"

namespace sc = survival_core;

namespace
{
const FLinearColor SlatePanel(.008f,.017f,.025f,.85f);
const FLinearColor Ink(.88f,.94f,.95f);
const FLinearColor Soft(.48f,.63f,.68f);
const FLinearColor Accent(.97f,.61f,.16f);
const FLinearColor Aqua(.14f,.79f,.91f);
const FLinearColor Danger(.95f,.16f,.12f);
const FLinearColor Track(.08f,.13f,.15f,.84f);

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
        Simulation->OnNotice.AddUObject(this,&ASurvivalHUD::Notice);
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
            const float Edge = I*4.f;
            const FLinearColor Red(.19f,.004f,.004f,.48f*(1-I/30.f));
            Box(Edge,Edge,W-2*Edge,4,Red);
            Box(Edge,H-Edge-4,W-2*Edge,4,Red);
            Box(Edge,Edge,4,H-2*Edge,Red);
            Box(W-Edge-4,Edge,4,H-2*Edge,Red);
        }
        Text(TEXT("YOU DIED"),CX,CY-72,70,Ink,.5f);
        Box(CX-34,CY+15,68,3,Danger);
        Text(Pad ? TEXT("Tap [Y] to respawn at Gémenos") : TEXT("Press [R] or [Enter] to respawn at Gémenos"),
             CX,CY+43,23,Ink,.5f);
        return;
    }

    // Pilot coordinates are +X east and -Y north.
    const float Yaw = static_cast<float>(FRotator::ClampAxis(PlayerOwner->GetControlRotation().Yaw + 90.));
    const auto& Sim = Session.simulation;
    const int32 Minutes = static_cast<int32>(Sim.clock().hour()*60.);
    Box(CX-232,20,464,71,SlatePanel);
    constexpr const TCHAR* Points[] = {TEXT("N"),TEXT("NE"),TEXT("E"),TEXT("SE"),TEXT("S"),TEXT("SW"),TEXT("W"),TEXT("NW")};
    const int32 Bearing = FMath::RoundToInt(Yaw/5.f);
    for (int32 I=Bearing-16; I<=Bearing+16; ++I)
    {
        const float X = CX+(I*5-Yaw)*2.65f;
        const int32 Tick = (I+72)%72;
        if (Tick%9 == 0) Text(Points[Tick/9],X,28,17,Tick ? Ink : Accent,.5f);
        else Box(X,35,1,Tick%3 ? 5 : 10,Soft);
    }
    Box(CX-1,46,2,8,Accent);
    Text(FString::Printf(TEXT("Gémenos — Provence     /     %02d:%02d     /     %s"),Minutes/60,Minutes%60,
                         WeatherName(Sim.weather())),CX,62,17,Ink,.5f,432);

    const float Base = H-203;
    Box(28,Base,317,127,SlatePanel);
    auto Bar = [&](int32 Index,const TCHAR* Name,double Amount,FLinearColor Color)
    {
        const float Y = Base+12+Index*28;
        Text(Name,44,Y,16,Ink);
        Box(134,Y+5,150,7,Track);
        Box(134,Y+5,150*static_cast<float>(FMath::Clamp(Amount/100.,0.,1.)),7,Color);
        Text(FString::FromInt(static_cast<int32>(FMath::CeilToInt(Amount))),328,Y,16,Ink,1);
    };
    const double Hp = SurvivalPilot::Health(Session);
    Bar(0,TEXT("HEALTH"),Hp,Hp < 45 ? Danger : FLinearColor(.24f,.84f,.47f));
    Bar(1,TEXT("STAMINA"),Host->Stamina(),Accent);
    Bar(2,TEXT("HUNGER"),100*(1-Session.physiology.inspect().hunger),{.97f,.37f,.10f});
    Bar(3,TEXT("THIRST"),100*(1-Session.physiology.inspect().thirst),Aqua);
    if (Hud.health.bleeding)
    {
        Box(28,Base-39,215,32,{.45f,.012f,.008f,.91f});
        Text(Pad ? TEXT("BLEEDING   Hold [Y]") : TEXT("BLEEDING   [H] Heal"),43,Base-32,17,Ink);
    }
    Box(28,H-68,748,38,SlatePanel);
    Text(Pad ? TEXT("[A] Jump    Hold [A] View    [X] Search    [Y] Reload    Hold [Y] Heal    [Menu] Pack") :
         TEXT("[P] View    [Tab] Pack    [F] Search    [L] Light    [R] Reload    [H] Heal    [X] Weapon    [F5] Save    [F9] Load"),
         43,H-57,16,Ink,0,718);

    const auto Gun = Live->weapon();
    const auto& Gear = Session.inventory.physical();
    const bool Rifle = Gun.definition == "carbine";
    const TCHAR* Model = Rifle ? TEXT("CARBINE   /   5.56") : TEXT("SIDEARM   /   9 mm");
    int32 Reserve = 0;
    for (const auto& [Id,Item] : Gear.items)
    {
        if (Item.definition == (Rifle ? "ammo_556x45" : "ammo") &&
            sc::contains(Gear,sc::slice_rig,Item.location) &&
            Gear.containers.at(Item.location).kind != sc::ContainerKind::Pouch)
            Reserve += static_cast<int32>(Item.count);
    }
    const float X0 = W-314;
    Box(X0,H-181,286,151,SlatePanel);
    Text(Model,X0+17,H-166,19,Ink);
    const bool First = Live->perspective() == sc::CameraMode::FirstPersonBodycam;
    Text(First ? TEXT("1P") : TEXT("3P"),W-46,H-166,18,Aqua,1);
    Text(FString::Printf(TEXT("%02u"),Gun.rounds),X0+16,H-139,51,Gun.rounds ? Ink : Danger);
    Text(FString::Printf(TEXT("/   %d"),Reserve),X0+105,H-119,24,Soft,0,95);
    Box(X0+17,H-82,251,4,Track);
    const bool Busy = Gun.step != sc::HandlingStep::None;
    if (Busy) Box(X0+17,H-82,251*ReloadFraction(Session,Gun),4,Accent);
    FString Status = FString::Printf(TEXT("COND   %d%%"),FMath::RoundToInt(static_cast<float>(Gun.condition*100)));
    if (Busy) Status = Gun.state.jam == sc::Jam::None ? TEXT("RELOADING") : TEXT("CLEARING");
    else if (Gun.state.jam != sc::Jam::None) Status = Pad ? TEXT("[Y] CLEAR JAM") : TEXT("[R] CLEAR JAM");
    else if (!Gun.rounds) Status = Pad ? TEXT("[Y] RELOAD") : TEXT("[R] RELOAD");
    Text(Status,X0+17,H-64,17,Busy || !Gun.rounds ? Accent : Soft,0,135);
    const bool Lit = Sim.actor()->flashlight;
    Text(Lit ? TEXT("LIGHT ON") : TEXT("LIGHT OFF"),W-46,H-64,17,Lit ? Aqua : Soft,1);

    if (Live->focus() == sc::UiFocus::Gameplay)
    {
        DrawRect(Ink,Canvas->SizeX*.5f-1,Canvas->SizeY*.5f-1,2,2);
        const FString Hint = Host->Prompt();
        if (!Hint.IsEmpty())
        {
            Box(CX-194,CY+68,388,42,SlatePanel);
            const FString Key = Hint == TEXT("Empty") ? TEXT("") : Pad ? TEXT("[X]   ") : TEXT("[F]   ");
            Text(Key+Hint,CX,CY+79,19,Ink,.5f,362);
        }
    }
    else
    {
        Box(0,0,W,H,{.004f,.009f,.015f,.58f});
        const float Left = CX-339, Top = CY-303;
        Box(Left,Top,678,606,{.009f,.019f,.028f,.97f});
        Box(Left,Top,678,3,Accent);
        Text(TEXT("FIELD PACK"),Left+32,Top+28,31,Ink);
        const auto Load = Session.inventory.load(sc::slice_rig);
        Text(FString::Printf(TEXT("%.1f / 45 kg"),Load ? static_cast<double>(Load->weight_grams)/1000. : 0.),
             Left+646,Top+37,19,Aqua,1);
        Text(TEXT("CARRIED"),Left+33,Top+88,15,Soft);
        Text(TEXT("QTY"),Left+485,Top+88,15,Soft,1);
        Text(TEXT("WEIGHT"),Left+645,Top+88,15,Soft,1);
        constexpr const char* Keys[] = {"cooked_food","water","bandage","medkit","cloth","ammo","ammo_556x45","sidearm","carbine"};
        constexpr const TCHAR* Labels[] = {TEXT("Rations"),TEXT("Water"),TEXT("Bandages"),TEXT("Medkits"),TEXT("Cloth"),
            TEXT("9 mm rounds"),TEXT("5.56 mm rounds"),TEXT("Sidearm"),TEXT("Carbine")};
        for (int32 I=0; I<UE_ARRAY_COUNT(Keys); ++I)
        {
            int32 Quantity = 0;
            int32 Grams = 0;
            const float Y = Top+116+I*38;
            for (const auto& [Id,Item] : Gear.items)
                if (Item.definition == Keys[I] && sc::contains(Gear,sc::slice_rig,Item.location))
                {
                    Quantity += static_cast<int32>(Item.count);
                    Grams += static_cast<int32>(Item.count*Gear.definitions.at(Item.definition).weight_grams);
                }
            const bool Equipped = Gun.definition == Keys[I];
            const auto Shade = Equipped ? Accent : Quantity ? Ink : Soft;
            Box(Left+32,Y,614,1,Track);
            Text(Labels[I],Left+34,Y+9,18,Shade);
            if (Equipped) Text(TEXT("IN HAND"),Left+248,Y+10,15,Accent);
            Text(FString::FromInt(Quantity),Left+485,Y+9,18,Shade,1);
            Text(FString::Printf(TEXT("%.2f kg"),Grams*.001),Left+646,Y+9,18,Shade,1);
        }
        Box(Left+32,Top+469,614,1,Track);
        Text(Pad ? TEXT("[Up] Eat    [Right] Drink    [Down] Treat    [Left] Craft bandage") :
             TEXT("[1] Eat food      [2] Drink water      [3] Treat wounds      [4] Craft bandage"),
             CX,Top+492,18,Accent,.5f,614);
        Text(TEXT("Bandage requires 2 cloth     /     Ammo totals include loaded rounds"),CX,Top+529,16,Soft,.5f,614);
        Text(Pad ? TEXT("Hold [Left] Cycle weapon     /     [Menu] Close") : TEXT("[X] Cycle weapon     /     [Tab] Close"),CX,Top+565,16,Ink,.5f);
    }

    const double Now = GetWorld()->GetTimeSeconds();
    Notices.RemoveAll([Now](const auto& Entry){return Now-Entry.Value >= 3.5;});
    for (int32 I=0; I<Notices.Num(); ++I)
    {
        const float Alpha = FMath::Clamp(static_cast<float>((3.5+Notices[I].Value-Now)*2),0.f,1.f);
        const float Y = 40+I*46;
        Box(W-440,Y,412,39,SlatePanel.CopyWithNewOpacity(.87f*Alpha));
        Box(W-440,Y,3,39,Accent.CopyWithNewOpacity(Alpha));
        Text(Notices[I].Key,W-423,Y+10,18,Ink.CopyWithNewOpacity(Alpha),0,380);
    }
}
