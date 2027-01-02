#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SurvivalInfectedEnemy.generated.h"

class USurvivalFigure;
class USurvivalSimulationSubsystem;

UCLASS()
class SURVIVALGAME_API ASurvivalInfectedEnemy : public ACharacter
{
    GENERATED_BODY()

public:
    ASurvivalInfectedEnemy();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void Hear(const FVector& Origin, double RadiusCm);
    void React();
    void Restore();
    uint64 PatientId = 0;
    bool IsDead() const;

private:
    enum class EMode { Roam, Investigate, Chase, Attack, Dead };
    EMode Mode = EMode::Roam;
    UPROPERTY() TObjectPtr<USurvivalFigure> Figure;
    UPROPERTY() TObjectPtr<USurvivalSimulationSubsystem> Host;
    FVector Home = FVector::ZeroVector;
    FVector Goal = FVector::ZeroVector;
    float Memory = 0;
    float Cooldown = 0;
    float Flinch = 0;
    float Collapse = 0;
    float SenseDelay = 0;
    float Dodge = 0;
    double Side = 1;
    bool bVisiblePlayer = false;
};
