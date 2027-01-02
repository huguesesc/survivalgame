#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SurvivalHUD.generated.h"

/** Canvas presentation only. Notices are transient, all other data comes from the live session. */
UCLASS()
class SURVIVALGAME_API ASurvivalHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
private:
    void Notice(const FString& Message);
    TArray<TPair<FString,double>> Notices;
};
