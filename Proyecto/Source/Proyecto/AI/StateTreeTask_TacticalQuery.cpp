#include "AI/StateTreeTask_TacticalQuery.h"
#include "AI/CustomAIController.h"
#include "AISystem.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryManager.h"
#include "GameFramework/Pawn.h"

namespace
{
	void CancelQuery(FStateTreeTask_TacticalQueryInstanceData& Data)
	{
		// AbortQuery puede invocar el callback; invalidar el puente primero.
		if (Data.PendingResult)
		{
			Data.PendingResult->bActive = false;
			if (!Data.PendingResult->bFinished && Data.RequestId != INDEX_NONE && Data.QueryManager.IsValid())
			{
				Data.QueryManager->AbortQuery(Data.RequestId);
			}
		}
		Data.RequestId = INDEX_NONE;
		Data.PendingResult.Reset();
		Data.QueryManager.Reset();
		Data.ActiveQuery = nullptr;
	}

	bool IsTargetCurrent(const FStateTreeTask_TacticalQueryInstanceData& Data)
	{
		const ACustomAIController* Controller = Data.QueryController.Get();
		return Controller && Controller->HasLineOfSight && Data.Target.IsValid()
			&& Controller->PerceivedPlayer == Data.Target.Get()
			&& Controller->GetSightRevision() == Data.SightRevision
			&& Data.QueryPawn.IsValid() && Controller->GetPawn() == Data.QueryPawn.Get();
	}
}

FStateTreeTask_TacticalQuery::FStateTreeTask_TacticalQuery()
{
	// Congelar entradas para que los bindings no cambien el dueño de una consulta en marcha.
	bShouldCopyBoundPropertiesOnTick = false;
	bShouldCopyBoundPropertiesOnExitState = false;
}

EStateTreeRunStatus FStateTreeTask_TacticalQuery::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	CancelQuery(Data);
	Data.Elapsed = 0.f;
	FVector* Destination = Data.Destination.GetMutablePtr<FVector>(Context);
	bool* ResultValid = Data.ResultValid.GetMutablePtr<bool>(Context);
	if (ResultValid)
	{
		*ResultValid = false;
	}
	if (Destination)
	{
		*Destination = FAISystem::InvalidLocation;
	}
	ACustomAIController* Controller = Data.AIController;
	if (!Destination || !ResultValid || !IsValid(Controller) || !Controller->HasLineOfSight
		|| !IsValid(Controller->PerceivedPlayer) || !IsValid(Controller->GetPawn()))
	{
		return EStateTreeRunStatus::Failed;
	}
	UEnvQueryManager* Manager = UEnvQueryManager::GetCurrent(Context.GetWorld());
	if (!Manager)
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.ActiveQuery = Data.QueryTemplate ? Data.QueryTemplate.Get() : Controller->GetTacticalQuery();
	Data.QueryManager = Manager;
	Data.QueryController = Controller;
	Data.QueryPawn = Controller->GetPawn();
	Data.Target = Controller->PerceivedPlayer;
	Data.SightRevision = Controller->GetSightRevision();
	Data.PendingResult = MakeShared<FNPCTacticalQueryResult>();
	TWeakPtr<FNPCTacticalQueryResult> WeakResult = Data.PendingResult;
	const TWeakObjectPtr<ACustomAIController> WeakController = Controller;
	const TWeakObjectPtr<APawn> WeakPawn = Data.QueryPawn;
	const TWeakObjectPtr<APawn> WeakTarget = Data.Target;
	const uint32 Revision = Data.SightRevision;
	const float Radius = FMath::Clamp(Controller->TacticalRadius, 100.f, 3000.f);

	// El dueño es el NPC; el contexto PerceivedPlayer representa al jugador por separado.
	FEnvQueryRequest Request(Data.ActiveQuery, Data.QueryPawn.Get());
	Request.SetFloatParam(TEXT("TacticalRadius"), Radius);
	Request.SetFloatParam(TEXT("TacticalSpacing"), Radius / 4.f);
	Data.RequestId = Request.Execute(EEnvQueryRunMode::SingleResult,
		FQueryFinishedSignature::CreateLambda([WeakResult, WeakController, WeakPawn, WeakTarget, Revision](TSharedPtr<FEnvQueryResult> Result)
		{
			TSharedPtr<FNPCTacticalQueryResult> Pending = WeakResult.Pin();
			if (!Pending || !Pending->bActive)
			{
				return;
			}
			Pending->bFinished = true;
			if (!WeakController.IsValid() || !WeakPawn.IsValid() || !WeakTarget.IsValid()
				|| !WeakController->HasLineOfSight || WeakController->GetSightRevision() != Revision
				|| WeakController->PerceivedPlayer != WeakTarget.Get() || WeakController->GetPawn() != WeakPawn.Get())
			{
				return;
			}
			if (Result && Result->IsSuccessful() && Result->Items.Num() > 0)
			{
				const FVector Location = Result->GetItemAsLocation(0);
				if (!Location.ContainsNaN() && FAISystem::IsValidLocation(Location))
				{
					Pending->Location = Location;
					Pending->bSucceeded = true;
				}
			}
			// No iniciar movimiento ni capturar punteros a los datos del StateTree aquí.
		}));
	if (Data.RequestId == INDEX_NONE)
	{
		CancelQuery(Data);
		return EStateTreeRunStatus::Failed;
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStateTreeTask_TacticalQuery::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.Elapsed += DeltaTime;
	bool* ResultValid = Data.ResultValid.GetMutablePtr<bool>(Context);
	FVector* Destination = Data.Destination.GetMutablePtr<FVector>(Context);
	if (!ResultValid || !Destination || !IsTargetCurrent(Data) || !Data.PendingResult)
	{
		if (ResultValid)
		{
			*ResultValid = false;
		}
		CancelQuery(Data);
		return EStateTreeRunStatus::Failed;
	}
	if (!Data.PendingResult->bFinished)
	{
		if (Data.Elapsed < FMath::Max(0.1f, Data.Timeout))
		{
			return EStateTreeRunStatus::Running;
		}
		CancelQuery(Data);
		return EStateTreeRunStatus::Failed;
	}
	Data.RequestId = INDEX_NONE;
	if (!Data.PendingResult->bSucceeded)
	{
		CancelQuery(Data);
		return EStateTreeRunStatus::Failed;
	}
	*Destination = Data.PendingResult->Location;
	*ResultValid = true;
	return EStateTreeRunStatus::Succeeded;
}

void FStateTreeTask_TacticalQuery::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	// Sólo conservar el resultado completado y vigente para el siguiente estado hermano.
	const bool bKeepResult = Data.PendingResult && Data.PendingResult->bFinished
		&& Data.PendingResult->bSucceeded && IsTargetCurrent(Data);
	if (!bKeepResult)
	{
		if (bool* ResultValid = Data.ResultValid.GetMutablePtr<bool>(Context))
		{
			*ResultValid = false;
		}
		if (FVector* Destination = Data.Destination.GetMutablePtr<FVector>(Context))
		{
			*Destination = FAISystem::InvalidLocation;
		}
	}
	CancelQuery(Data);
	Data.QueryController.Reset();
	Data.QueryPawn.Reset();
	Data.Target.Reset();
}
