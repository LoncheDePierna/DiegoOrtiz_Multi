#include "AI/StateTreeTask_FindCover.h"
#include "StateTreeExecutionContext.h"
#include "AIController.h"
#include "AISystem.h"
#include "GameFramework/Pawn.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryManager.h"
#include "Tasks/AITask_MoveTo.h"

EStateTreeRunStatus FStateTreeTask_FindCover::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	ExitState(Context, Transition);
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	Data.CoverLocation = FVector::ZeroVector;
	Data.bHasCoverLocation = false;
	Data.ElapsedTime = 0.f;
	AAIController* Controller = Data.AIController;
	APawn* Pawn = IsValid(Controller) ? Controller->GetPawn() : nullptr;
	UEnvQueryManager* Manager = UEnvQueryManager::GetCurrent(Context.GetWorld());
	
	if (!IsValid(Data.CoverQuery) || !IsValid(Pawn) || !Manager)
	{
		return EStateTreeRunStatus::Failed;
	}

	Data.QueryPawn = Pawn;
	Data.QueryManager = Manager;
	Data.AsyncBridge = MakeShared<FEQSAsyncBridge>();
	TWeakPtr<FEQSAsyncBridge> WeakBridge = Data.AsyncBridge;
	TWeakObjectPtr<AAIController> WeakController = Controller;
	TWeakObjectPtr<APawn> WeakPawn = Pawn;
	FEnvQueryRequest Request(Data.CoverQuery, Pawn);
	
	Data.QueryRequestId = Request.Execute(Data.RunMode,
		FQueryFinishedSignature::CreateLambda([WeakBridge, WeakController, WeakPawn](TSharedPtr<FEnvQueryResult> Result)
		{
			TSharedPtr<FEQSAsyncBridge> Bridge = WeakBridge.Pin();
			if (!Bridge || !Bridge->bActive)
			{
				return;
			}
			
			Bridge->Result = ECoverQueryResult::Failed;
			
			if (!WeakController.IsValid() || !WeakPawn.IsValid() || WeakController->GetPawn() != WeakPawn.Get())
			{
				return;
			}
			
			if (Result.IsValid() && Result->IsSuccessful() && Result->Items.Num() > 0)
			{
				const FVector Location = Result->GetItemAsLocation(0);
				if (!Location.ContainsNaN() && FAISystem::IsValidLocation(Location))
				{
					Bridge->ResultLocation = Location;
					Bridge->Result = ECoverQueryResult::Succeeded;
				}
			}
			
		}));
	
	return Data.QueryRequestId == INDEX_NONE ? EStateTreeRunStatus::Failed : EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStateTreeTask_FindCover::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	
	if (!IsValid(Data.AIController) || 
		!Data.QueryPawn.IsValid() || 
		Data.AIController->GetPawn() != 
		Data.QueryPawn.Get() || 
		!Data.AsyncBridge)
	{
		return EStateTreeRunStatus::Failed;
	}
	
	Data.ElapsedTime += DeltaTime;
	
	if (Data.MoveTask)
	{
		if (Data.MoveTask->IsFinished())
		{
			return Data.MoveTask->WasMoveSuccessful() ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
		}
		
		return Data.ElapsedTime >= FMath::Max(0.1f, Data.MoveTimeout) ? EStateTreeRunStatus::Failed : EStateTreeRunStatus::Running;
	}
	
	if (Data.AsyncBridge->Result == ECoverQueryResult::Processing)
	{
		return Data.ElapsedTime >= FMath::Max(0.1f, Data.QueryTimeout) ? EStateTreeRunStatus::Failed : EStateTreeRunStatus::Running;
	}

	Data.QueryRequestId = INDEX_NONE;
	if (Data.AsyncBridge->Result == ECoverQueryResult::Failed)
	{
		return EStateTreeRunStatus::Failed;
	}
	
	Data.CoverLocation = Data.AsyncBridge->ResultLocation;
	Data.bHasCoverLocation = true;
	if (!Data.bMoveToCover)
	{
		return EStateTreeRunStatus::Succeeded;
	}
	
	Data.MoveTask = UAITask_MoveTo::AIMoveTo(Data.AIController, Data.CoverLocation, nullptr,
		Data.AcceptanceRadius, EAIOptionFlag::Enable, EAIOptionFlag::Disable,
		true, false, false, EAIOptionFlag::Enable, EAIOptionFlag::Enable);
	
	if (!Data.MoveTask)
	{
		return EStateTreeRunStatus::Failed;
	}
	
	Data.ElapsedTime = 0.f;
	Data.MoveTask->ReadyForActivation();
	return EStateTreeRunStatus::Running;
}

void FStateTreeTask_FindCover::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);

	if (Data.AsyncBridge)
	{
		Data.AsyncBridge->bActive = false;
	}
	
	if (Data.QueryRequestId != INDEX_NONE && Data.QueryManager.IsValid()
		&& Data.AsyncBridge && Data.AsyncBridge->Result == ECoverQueryResult::Processing)
	{
		Data.QueryManager->AbortQuery(Data.QueryRequestId);
	}
	
	Data.QueryRequestId = INDEX_NONE;
	Data.AsyncBridge.Reset();
	Data.QueryManager.Reset();
	Data.QueryPawn.Reset();
	
	if (Data.MoveTask && !Data.MoveTask->IsFinished())
	{
		Data.MoveTask->ExternalCancel();
	}
	Data.MoveTask = nullptr;
	Data.ElapsedTime = 0.f;
}
