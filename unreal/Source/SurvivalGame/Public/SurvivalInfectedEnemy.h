#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SurvivalInfectedEnemy.generated.h"

class USurvivalFigure;
class USurvivalMannequin;
class USurvivalSimulationSubsystem;

UCLASS()
class SURVIVALGAME_API ASurvivalInfectedEnemy : public ACharacter
{
    GENERATED_BODY()

public:
    ASurvivalInfectedEnemy(const FObjectInitializer& ObjectInitializer);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void Hear(const FVector& Origin, double RadiusCm);
    /** Flinch away from a shot. The push also carries the fall if the core reports the patient down. */
    void React(const FVector& Push = FVector::ZeroVector, const FVector& Point = FVector::ZeroVector);
    void Restore();
    uint64 PatientId = 0;
    bool IsDead() const;

private:
    void GoLimp();
    void StandUp();
    enum class EMode { Roam, Investigate, Chase, Attack, Dead };
    EMode Mode = EMode::Roam;
    UPROPERTY() TObjectPtr<USurvivalFigure> Figure;
    UPROPERTY() TObjectPtr<USurvivalSimulationSubsystem> Host;
    FVector LastPush = FVector::ZeroVector;
    FVector LastPoint = FVector::ZeroVector;
    float Arms = 0;
    float Gait = 0;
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
