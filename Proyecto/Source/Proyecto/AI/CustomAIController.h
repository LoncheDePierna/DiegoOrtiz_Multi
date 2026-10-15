#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "CustomAIController.generated.h"

class UStateTreeAIComponent;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UEnvQuery;

UCLASS()
class PROYECTO_API ACustomAIController : public AAIController
{
	GENERATED_BODY()
public:
	ACustomAIController();
	
	UFUNCTION(BlueprintCallable, Category = "AI")
	void RequestCover();

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "AI|Sight")
	TObjectPtr<APawn> PerceivedPlayer;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "AI|Sight")
	bool HasLineOfSight = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Tactical", meta = (ClampMin = "100.0", ClampMax = "3000.0", Units = "cm"))
	float TacticalRadius = 1000.f;

	uint32 GetSightRevision() const { return SightRevision; }
	UEnvQuery* GetTacticalQuery();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Sight")
	TObjectPtr<UAIPerceptionComponent> SightPerception;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Sight")
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

private:
	void StartStateTree();
	void InitializeSight();
	void RegisterSightSource(AActor* Actor);
	void SetVisiblePlayer(APawn* Player);

	UFUNCTION()
	void OnSightUpdated(AActor* Actor, FAIStimulus Stimulus);

	UFUNCTION()
	void OnPlayerDestroyed(AActor* Actor);

	UPROPERTY(Transient)
	TObjectPtr<UEnvQuery> TacticalQuery;

	FDelegateHandle ActorSpawnedHandle;
	uint32 SightRevision = 0;
};
