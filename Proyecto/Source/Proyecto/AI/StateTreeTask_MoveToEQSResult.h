#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "StateTreeTask_MoveToEQSResult.generated.h"

class AAIController;
class APawn;
class UAITask_MoveTo;

USTRUCT()
struct PROYECTO_API FStateTreeTask_MoveToEQSResultInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	UPROPERTY(EditAnywhere, Category = "Input")
	FVector TargetLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Input")
	bool HasTargetLocation = false;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", Units = "cm"))
	float AcceptanceRadius = 75.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.1", Units = "s"))
	float ResultWaitTimeout = 12.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.1", Units = "s"))
	float MoveTimeout = 30.f;

	UPROPERTY(Transient)
	TObjectPtr<UAITask_MoveTo> MoveTask = nullptr;

	TWeakObjectPtr<AAIController> ExecutionController;
	TWeakObjectPtr<APawn> ExecutionPawn;
	float ResultWaitElapsed = 0.f;
	float MoveElapsed = 0.f;
	bool bMoveStarted = false;
	EStateTreeRunStatus ExecutionStatus = EStateTreeRunStatus::Running;
};

USTRUCT(meta = (DisplayName = "Move To EQS Result"))
struct PROYECTO_API FStateTreeTask_MoveToEQSResult : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStateTreeTask_MoveToEQSResultInstanceData;

	FStateTreeTask_MoveToEQSResult();
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
