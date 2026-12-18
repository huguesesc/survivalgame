#include "SurvivalCoreSubsystem.h"

void USurvivalCoreSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    // Future composition point for a local authority or a remote command transport.
}

void USurvivalCoreSubsystem::Deinitialize()
{
    // Detach consumers and release the session here before the game instance shuts down.
    Super::Deinitialize();
}
