#include "AI/StateTreeTask_MoveToEQSResult.h"
#include "AIController.h"
#include "AISystem.h"
#include "GameFramework/Pawn.h"
#include "StateTreeExecutionContext.h"
#include "Tasks/AITask_MoveTo.h"

namespace
{
	using FMoveData = FStateTreeTask_MoveToEQSResultInstanceData;

	void CancelOwnMove(FMoveData& Data)
	{
		// No usar StopMovement: podría cancelar una petición de otra tarea.
		if (IsValid(Data.MoveTask) && !Data.MoveTask->IsFinished())
		{
			Data.MoveTask->ExternalCancel();
		}
		Data.MoveTask = nullptr;
	}

	EStateTreeRunStatus Finish(FMoveData& Data, EStateTreeRunStatus Status)
	{
		if (Status == EStateTreeRunStatus::Failed)
		{
			CancelOwnMove(Data);
		}
		Data.ExecutionStatus = Status;
		return Status;
	}

	EStateTreeRunStatus UpdateMove(FMoveData& Data, float DeltaTime)
	{
		if (Data.ExecutionStatus != EStateTreeRunStatus::Running)
		{
			return Data.ExecutionStatus;
		}
		AAIController* Controller = Data.ExecutionController.Get();
		if (!IsValid(Controller) || Data.AIController != Controller || !Data.ExecutionPawn.IsValid()
			|| Controller->GetPawn() != Data.ExecutionPawn.Get())
		{
			return Finish(Data, EStateTreeRunStatus::Failed);
		}
		if (Data.bMoveStarted)
		{
			if (!IsValid(Data.MoveTask))
			{
				return Finish(Data, EStateTreeRunStatus::Failed);
			}
			if (Data.MoveTask->IsFinished())
			{
				return Finish(Data, Data.MoveTask->WasMoveSuccessful()
					? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed);
			}
			Data.MoveElapsed += DeltaTime;
			return Data.MoveElapsed >= FMath::Max(0.1f, Data.MoveTimeout)
				? Finish(Data, EStateTreeRunStatus::Failed) : EStateTreeRunStatus::Running;
		}

		Data.ResultWaitElapsed += DeltaTime;
		if (Data.ResultWaitElapsed >= FMath::Max(0.1f, Data.ResultWaitTimeout))
		{
			return Finish(Data, EStateTreeRunStatus::Failed);
		}
		if (!Data.HasTargetLocation)
		{
			return EStateTreeRunStatus::Running;
		}
		// El origen es válido; sólo rechazar coordenadas no finitas o el valor inválido del motor.
		if (Data.TargetLocation.ContainsNaN() || !FAISystem::IsValidLocation(Data.TargetLocation))
		{
			return Finish(Data, EStateTreeRunStatus::Failed);
		}
		Data.bMoveStarted = true;
		Data.MoveElapsed = 0.f;
		// No bloquear el BrainComponent: el StateTree debe seguir recibiendo Tick y eventos.
		Data.MoveTask = UAITask_MoveTo::AIMoveTo(Controller, Data.TargetLocation, nullptr,
			Data.AcceptanceRadius, EAIOptionFlag::Enable, EAIOptionFlag::Disable,
			true, false, false, EAIOptionFlag::Enable, EAIOptionFlag::Enable);
		if (!IsValid(Data.MoveTask))
		{
			return Finish(Data, EStateTreeRunStatus::Failed);
		}
		Data.MoveTask->ReadyForActivation();
		if (Data.MoveTask->IsFinished())
		{
			return Finish(Data, Data.MoveTask->WasMoveSuccessful()
				? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed);
		}
		return EStateTreeRunStatus::Running;
	}
}

FStateTreeTask_MoveToEQSResult::FStateTreeTask_MoveToEQSResult()
{
	bShouldCallTick = true;
	bShouldCallTickOnlyOnEvents = false;
	// EQS puede publicar sus salidas después de EnterState.
	bShouldCopyBoundPropertiesOnTick = true;
	bShouldCopyBoundPropertiesOnExitState = false;
}

EStateTreeRunStatus FStateTreeTask_MoveToEQSResult::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	ExitState(Context, Transition);
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	Data.ExecutionController = Data.AIController.Get();
	Data.ExecutionPawn = IsValid(Data.AIController) ? Data.AIController->GetPawn() : nullptr;
	return UpdateMove(Data, 0.f);
}

EStateTreeRunStatus FStateTreeTask_MoveToEQSResult::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	return UpdateMove(Data, DeltaTime);
}

void FStateTreeTask_MoveToEQSResult::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	CancelOwnMove(Data);
	Data.ExecutionController.Reset();
	Data.ExecutionPawn.Reset();
	Data.ResultWaitElapsed = 0.f;
	Data.MoveElapsed = 0.f;
	Data.bMoveStarted = false;
	Data.ExecutionStatus = EStateTreeRunStatus::Running;
}
