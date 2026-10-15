#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "StateTreePropertyRef.h"
#include "StateTreeTask_TacticalQuery.generated.h"

class ACustomAIController;
class APawn;
class UEnvQuery;
class UEnvQueryManager;

struct FNPCTacticalQueryResult
{
	bool bActive = true;
	bool bFinished = false;
	bool bSucceeded = false;
	FVector Location = FVector::ZeroVector;
};

USTRUCT()
struct PROYECTO_API FStateTreeTask_TacticalQueryInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<ACustomAIController> AIController;

	// Referencias a parámetros del padre Táctico; sobreviven al estado de consulta.
	UPROPERTY(EditAnywhere, Category = Out, meta = (RefType = "/Script/CoreUObject.Vector"))
	FStateTreePropertyRef Destination;

	UPROPERTY(EditAnywhere, Category = Out, meta = (RefType = "bool"))
	FStateTreePropertyRef ResultValid;

	// Vacío usa la plantilla nativa de distanciamiento.
	UPROPERTY(EditAnywhere, Category = Parameter)
	TObjectPtr<UEnvQuery> QueryTemplate;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.1"))
	float Timeout = 8.f;

	UPROPERTY(Transient)
	TObjectPtr<UEnvQuery> ActiveQuery;

	TSharedPtr<FNPCTacticalQueryResult> PendingResult;
	TWeakObjectPtr<UEnvQueryManager> QueryManager;
	TWeakObjectPtr<ACustomAIController> QueryController;
	TWeakObjectPtr<APawn> QueryPawn;
	TWeakObjectPtr<APawn> Target;

	uint32 SightRevision = 0;
	int32 RequestId = INDEX_NONE;
	float Elapsed = 0.f;
};

USTRUCT(meta = (DisplayName = "Run Tactical EQS", Category = "AI"))
struct PROYECTO_API FStateTreeTask_TacticalQuery : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStateTreeTask_TacticalQueryInstanceData;

	FStateTreeTask_TacticalQuery();
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
