#include "SurvivalGameMode.h"
#include "SurvivalCharacter.h"
#include "SurvivalHUD.h"
#include "SurvivalPlayerController.h"

ASurvivalGameMode::ASurvivalGameMode()
{
    HUDClass = ASurvivalHUD::StaticClass();
    DefaultPawnClass = ASurvivalCharacter::StaticClass();
    PlayerControllerClass = ASurvivalPlayerController::StaticClass();
}
