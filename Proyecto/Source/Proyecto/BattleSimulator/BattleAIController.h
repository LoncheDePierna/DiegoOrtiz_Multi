#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "BattleSimulator/BattleTypes.h"
#include "BattleAIController.generated.h"

class UStateTreeAIComponent;
class UAIPerceptionComponent;
class ABattleUnit;

/** Percepcion (Sight), seleccion de objetivo con histeresis, memoria acotada e instancia del StateTree. Sin Tick. */
UCLASS()
class PROYECTO_API ABattleAIController : public AAIController
{
	GENERATED_BODY()

public:
	ABattleAIController();

	UPROPERTY(VisibleAnywhere, Category = "Battle") TObjectPtr<UStateTreeAIComponent> StateTreeComp;

	/** Segundos que se recuerda la ultima posicion tras perder visión. */
	UPROPERTY(EditAnywhere, Category = "Battle|Perception") float SearchMemoryTime = 5.f;
	/** Un nuevo enemigo reemplaza al actual si esta al menos este % mas cerca (0.25 = 25%). */
	UPROPERTY(EditAnywhere, Category = "Battle|Perception") float RetargetImprovement = 0.25f;

	ABattleUnit* GetUnit() const;
	ABattleUnit* GetTarget() const { return Target.Get(); }
	bool HasTarget() const;
	bool HasLastKnown() const;
	FVector GetLastKnownLocation() const { return LastKnownLocation; }
	void ClearLastKnown() { bHasLastKnown = false; }

	/** Reevaluacion barata del objetivo (llamada a ~5 Hz desde el Evaluator). */
	void ReevaluateTarget();
	void NotifyDamaged(ABattleUnit* Source);
	void HandleOwnerDied();
	int32 GetTargetRevision() const { return TargetRevision; }

	// Snapshot de la amenaza para consultas EQS (no depende de que Sight siga activo).
	bool HasThreatSnapshot() const { return bThreatSnapshot; }
	FVector ThreatSnapshotLocation = FVector::ZeroVector;
	FRotator ThreatSnapshotRotation = FRotator::ZeroRotator;
	void CaptureThreatSnapshot();

	// ETeamAttitude
	virtual FGenericTeamId GetGenericTeamId() const override;
	virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

private:
	UFUNCTION()
	void OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);
	void SetTarget(ABattleUnit* NewTarget);
	void PruneInvalid();

	TArray<TWeakObjectPtr<ABattleUnit>> PerceivedEnemies;
	TWeakObjectPtr<ABattleUnit> Target;
	FVector LastKnownLocation = FVector::ZeroVector;
	bool bHasLastKnown = false;
	bool bThreatSnapshot = false;
	double LastKnownTime = -1000.0;
	int32 TargetRevision = 0;
};
