#include "SurvivalGameMode.h"
#include "SurvivalCharacter.h"
#include "SurvivalPlayerController.h"

ASurvivalGameMode::ASurvivalGameMode()
{
    DefaultPawnClass = ASurvivalCharacter::StaticClass();
    PlayerControllerClass = ASurvivalPlayerController::StaticClass();
}
