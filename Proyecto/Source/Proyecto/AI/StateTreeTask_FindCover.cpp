#include "StateTreeTask_FindCover.h"
#include "StateTreeExecutionContext.h"
#include "AIController.h"
#include "EnvironmentQuery/EnvQueryManager.h"

EStateTreeRunStatus FStateTreeTask_FindCover::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);

	AAIController* AIController = Cast<AAIController>(Context.GetOwner());
	if (!InstanceData.CoverQuery || !AIController)
	{
		return EStateTreeRunStatus::Failed;
	}

	APawn* ControlledPawn = AIController->GetPawn();
	if (!ControlledPawn)
	{
		return EStateTreeRunStatus::Failed;
	}

	// Creamos el contenedor compartido en el heap
	TSharedPtr<FEQSAsyncBridge> Bridge = MakeShared<FEQSAsyncBridge>();
	InstanceData.AsyncBridge = Bridge;

	FEnvQueryRequest QueryRequest(InstanceData.CoverQuery, ControlledPawn);
	TWeakObjectPtr<AAIController> WeakController = AIController;

	// La lambda captura 'Bridge' por valor (copia el TSharedPtr, aumentando su ref count)
	InstanceData.QueryRequestId = QueryRequest.Execute(
		InstanceData.RunMode,
		FQueryFinishedSignature::CreateLambda([WeakController, Bridge](TSharedPtr<FEnvQueryResult> Result)
		{
			// Si el Controller o el Bridge ya no existen, salimos
			if (!WeakController.IsValid() || !Bridge.IsValid())
			{
				return;
			}

			if (Result.IsValid() && Result->IsSuccessful())
			{
				Bridge->ResultLocation = Result->GetItemAsLocation(0);
				Bridge->Result = ECoverQueryResult::Succeeded;
			}
			else
			{
				Bridge->Result = ECoverQueryResult::Failed;
			}
		})
	);

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStateTreeTask_FindCover::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);

	if (InstanceData.AsyncBridge.IsValid())
	{
		if (InstanceData.AsyncBridge->Result == ECoverQueryResult::Succeeded)
		{
			InstanceData.CoverLocation = InstanceData.AsyncBridge->ResultLocation;
			return EStateTreeRunStatus::Succeeded;
		}
		
		if (InstanceData.AsyncBridge->Result == ECoverQueryResult::Failed)
		{
			return EStateTreeRunStatus::Failed;
		}
	}

	return EStateTreeRunStatus::Running;
}

void FStateTreeTask_FindCover::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);

	// Si el estado cambia antes de que el EQS termine, abortamos la consulta para no gastar CPU
	if (InstanceData.QueryRequestId != INDEX_NONE)
	{
		if (UWorld* World = Context.GetWorld())
		{
			if (UEnvQueryManager* EQSManager = UEnvQueryManager::GetCurrent(World))
			{
				EQSManager->AbortQuery(InstanceData.QueryRequestId);
			}
		}
		InstanceData.QueryRequestId = INDEX_NONE;
	}

	// Liberamos la referencia del puente
	InstanceData.AsyncBridge.Reset();
}