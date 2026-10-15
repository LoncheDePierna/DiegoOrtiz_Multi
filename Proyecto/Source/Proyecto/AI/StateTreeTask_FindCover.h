#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "StateTreeTask_FindCover.generated.h"

class UEnvQuery;
class UEnvQueryManager;
class AAIController;
class APawn;
class UAITask_MoveTo;

UENUM()
enum class ECoverQueryResult : uint8
{
	Processing,
	Succeeded,
	Failed
};

// Cada ejecución tiene su puente: un callback anterior no toca datos de otra entrada.
struct FEQSAsyncBridge
{
	bool bActive = true;
	ECoverQueryResult Result = ECoverQueryResult::Processing;
	FVector ResultLocation = FVector::ZeroVector;
};

USTRUCT()
struct PROYECTO_API FStateTreeTask_FindCoverInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<UEnvQuery> CoverQuery = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TEnumAsByte<EEnvQueryRunMode::Type> RunMode = EEnvQueryRunMode::SingleResult;
	
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bMoveToCover = false;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0"))
	float AcceptanceRadius = 75.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.1"))
	float QueryTimeout = 10.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.1"))
	float MoveTimeout = 30.f;

	UPROPERTY(EditAnywhere, Category = "Output")
	FVector CoverLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Output")
	bool bHasCoverLocation = false;

	UPROPERTY(Transient)
	TObjectPtr<UAITask_MoveTo> MoveTask = nullptr;

	TSharedPtr<FEQSAsyncBridge> AsyncBridge;
	TWeakObjectPtr<UEnvQueryManager> QueryManager;
	TWeakObjectPtr<APawn> QueryPawn;
	int32 QueryRequestId = INDEX_NONE;
	float ElapsedTime = 0.f;
};

USTRUCT(meta = (DisplayName = "Find Cover (EQS)"))
struct PROYECTO_API FStateTreeTask_FindCover : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStateTreeTask_FindCoverInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
