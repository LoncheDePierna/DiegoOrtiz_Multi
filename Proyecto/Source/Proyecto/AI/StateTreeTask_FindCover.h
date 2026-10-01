#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "StateTreeTask_FindCover.generated.h"

class UEnvQuery;
class AAIController;

// 1. Estados posibles para el resultado asíncrono
UENUM()
enum class ECoverQueryResult : uint8
{
	Processing,
	Succeeded,
	Failed
};

// 2. Estructura puente (aquí es de donde sale)
struct FEQSAsyncBridge
{
	ECoverQueryResult Result = ECoverQueryResult::Processing;
	FVector ResultLocation = FVector::ZeroVector;
};

USTRUCT()
struct PROYECTO_API FStateTreeTask_FindCoverInstanceData
{
	GENERATED_BODY()

	//Entrada: Query a ejecutar
	UPROPERTY(EditAnywhere, Category = "EQS")
	TObjectPtr<UEnvQuery> CoverQuery = nullptr;

	UPROPERTY(EditAnywhere, Category = "EQS")
	TEnumAsByte<EEnvQueryRunMode::Type> RunMode = EEnvQueryRunMode::SingleResult;

	//Salida: Ubicación encontrada (Output permite enlazar a variables del StateTree)
	UPROPERTY(EditAnywhere, Category = "Output", meta = (Output))
	FVector CoverLocation = FVector::ZeroVector;

	//Estado interno
	UPROPERTY()
	EStateTreeRunStatus ExecutionStatus = EStateTreeRunStatus::Running;

	// Puntero compartido hacia el resultado del EQS
	TSharedPtr<FEQSAsyncBridge> AsyncBridge = nullptr;

	int32 QueryRequestId = INDEX_NONE;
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