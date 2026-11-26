#include "BattleSimulator/BattleStateTreeNodes.h"
#include "BattleSimulator/BattleUnit.h"
#include "BattleSimulator/BattleAIController.h"
#include "BattleSimulator/BattleManager.h"
#include "BattleSimulator/BattleMarkov.h"
#include "StateTreeExecutionContext.h"
#include "AIController.h"
#include "AISystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryManager.h"
#include "GameFramework/Pawn.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

namespace BattleST
{
	ABattleUnit* UnitOf(AAIController* C) { return C ? Cast<ABattleUnit>(C->GetPawn()) : nullptr; }
	ABattleAIController* BCtl(AAIController* C) { return Cast<ABattleAIController>(C); }

	/** Un solo dueño de movimiento: cada estado hoja pide su MoveTo y lo cancela al salir. */
	bool MoveTo(AAIController* C, const FVector& Dest, float Accept)
	{
		if (!C) return false;
		const EPathFollowingRequestResult::Type R = C->MoveToLocation(Dest, Accept, true, true, false, true, nullptr, true);
		return R != EPathFollowingRequestResult::Failed;
	}

	void FaceTarget(ABattleUnit* U, const AActor* T)
	{
		if (!U || !T) return;
		FVector D = T->GetActorLocation() - U->GetActorLocation(); D.Z = 0.f;
		if (!D.IsNearlyZero()) U->SetActorRotation(D.Rotation());
	}

	/** Mueve un punto 'Dist' cm alejandose de From. */
	FVector AwayPoint(const FVector& Me, const FVector& From, float Dist)
	{
		FVector D = Me - From; D.Z = 0.f;
		if (D.IsNearlyZero()) D = FVector(1, 0, 0);
		return Me + D.GetSafeNormal() * Dist;
	}
}
using namespace BattleST;

// =============================================================================================
// Evaluator
// =============================================================================================
// Evaluator: sensa el contexto del agente para que las Tasks y condiciones solo lo lean.
void FBattleContextEvaluator::TreeStart(FStateTreeExecutionContext& Context) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	// Escalonar para que no coincidan todos los agentes en el mismo frame.
	D.FastAcc = FMath::FRand() * D.FastInterval;
	D.SlowAcc = FMath::FRand() * D.SlowInterval;
}

// Datos baratos cada tick; objetivo y vision (rapido) y aliados heridos (lento) por intervalos.
void FBattleContextEvaluator::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	ABattleAIController* C = BCtl(D.AIController);
	ABattleUnit* U = C ? C->GetUnit() : nullptr;
	if (!U)
	{
		D.IsDead = true; D.ControlledUnit = nullptr;
		return;
	}
	// Campos baratos (eventos de salud/estado ya cacheados en la unidad).
	D.ControlledUnit = U;
	D.Team = U->Team;
	D.Archetype = U->Archetype;
	D.IsDead = !U->IsAlive();
	D.IsStunned = U->IsStunned();
	D.HealthNormalized = U->GetHealthNormalized();
	D.IsCriticalHealth = U->IsCriticalHealth();
	D.Ammo = U->Ammo;
	D.NeedsReload = U->Stats.Magazine > 0 && U->Ammo <= 0;
	D.CurrentTacticalState = U->CurrentTactic;
	D.HasLastKnown = C->HasLastKnown();
	D.LastKnownEnemyLocation = C->GetLastKnownLocation();

	D.FastAcc += DeltaTime;
	if (D.FastAcc >= D.FastInterval)
	{
		D.FastAcc = FMath::Fmod(D.FastAcc, D.FastInterval);
		C->ReevaluateTarget();
		ABattleUnit* T = C->GetTarget();
		D.TargetEnemy = T;
		D.HasTarget = C->HasTarget();
		if (T && D.HasTarget)
		{
			D.DistanceToTarget = U->EdgeDistanceTo(T);
			D.HasLineOfSight = U->HasWorldLineOfSight(T);
			D.InAttackRange = D.DistanceToTarget <= U->Stats.MaxRange && D.DistanceToTarget >= U->Stats.MinRange;
		}
		else
		{
			D.DistanceToTarget = 0.f; D.HasLineOfSight = false; D.InAttackRange = false;
		}
	}

	D.SlowAcc += DeltaTime;
	if (D.SlowAcc >= D.SlowInterval)
	{
		D.SlowAcc = FMath::Fmod(D.SlowAcc, D.SlowInterval);
		D.WoundedAlly = nullptr; D.HasWoundedAlly = false; D.AllyHealthNormalized = 1.f; D.CanHeal = false;
		if (U->Archetype == EBattleArchetype::Healer)
		{
			if (ABattleManager* M = ABattleManager::Get(U->GetWorld()))
			{
				ABattleUnit* A = M->FindWoundedAlly(U, D.AllyRadius);
				D.WoundedAlly = A;
				D.HasWoundedAlly = A != nullptr;
				if (A)
				{
					D.AllyHealthNormalized = A->GetHealthNormalized();
					FString Why;
					D.CanHeal = U->CanHeal(A, &Why) || Why == TEXT("cooldown");
					U->DebugHealTarget = A;
				}
				else U->DebugHealTarget = nullptr;
			}
		}
	}
	D.InCombat = D.HasTarget || (U->Archetype == EBattleArchetype::Healer && D.HasWoundedAlly);
}

// =============================================================================================
// Condiciones
// =============================================================================================
// Condicion booleana: compara una bandera del Evaluator con el valor esperado.
bool FBattleFlagCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& D = Context.GetInstanceData(*this);
	return D.bValue == D.bExpected;
}

// Condicion de tactica: permite la transicion elegida por Decide.
bool FBattleTacticCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& D = Context.GetInstanceData(*this);
	return D.Value == D.Expected;
}

// =============================================================================================
// Wait (Initialize / Idle)
// =============================================================================================
// Espera detenido durante un tiempo (con variacion aleatoria).
FBattleWaitTask::FBattleWaitTask() { bShouldCallTick = true; bShouldCopyBoundPropertiesOnTick = false; }

EStateTreeRunStatus FBattleWaitTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	ABattleUnit* U = UnitOf(D.AIController);
	if (!U || !U->IsAlive()) return EStateTreeRunStatus::Failed;
	D.Remaining = FMath::Max(0.05f, D.Duration + FMath::FRandRange(-D.RandomDeviation, D.RandomDeviation));
	U->SetDebugLabel(D.Label);
	if (D.AIController) D.AIController->StopMovement();
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBattleWaitTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	D.Remaining -= DeltaTime;
	return D.Remaining <= 0.f ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}

void FBattleWaitTask::ExitState(FStateTreeExecutionContext&, const FStateTreeTransitionResult&) const {}

// =============================================================================================
// Hold (Dead / Stun)
// =============================================================================================
// Mantiene a la unidad quieta; en Stun termina al recuperarse.
FBattleHoldTask::FBattleHoldTask() { bShouldCallTick = true; bShouldCopyBoundPropertiesOnTick = false; }

EStateTreeRunStatus FBattleHoldTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	if (D.AIController) D.AIController->StopMovement();
	if (ABattleUnit* U = UnitOf(D.AIController)) U->SetDebugLabel(D.Label);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBattleHoldTask::Tick(FStateTreeExecutionContext& Context, const float) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	if (D.bFinishWhenNotStunned)
	{
		const ABattleUnit* U = UnitOf(D.AIController);
		if (!U || !U->IsStunned()) return EStateTreeRunStatus::Succeeded;
	}
	return EStateTreeRunStatus::Running;
}

void FBattleHoldTask::ExitState(FStateTreeExecutionContext&, const FStateTreeTransitionResult&) const {}

// =============================================================================================
// Patrol / Search
// =============================================================================================
// Camina a un punto de patrulla o a la ultima posicion conocida.
FBattlePatrolTask::FBattlePatrolTask() { bShouldCallTick = true; bShouldCopyBoundPropertiesOnTick = false; }

EStateTreeRunStatus FBattlePatrolTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	D.Elapsed = 0.f; D.bStarted = false;
	ABattleUnit* U = UnitOf(D.AIController);
	ABattleAIController* C = BCtl(D.AIController);
	if (!U || !C || !U->IsAlive()) return EStateTreeRunStatus::Failed;

	FVector Dest;
	if (D.bSearchLastKnown)
	{
		if (!C->HasLastKnown()) return EStateTreeRunStatus::Failed;
		Dest = C->GetLastKnownLocation();
		U->SetDebugLabel(TEXT("Search"));
	}
	else
	{
		ABattleManager* M = ABattleManager::Get(U->GetWorld());
		bool bOk = false;
		for (int32 i = 0; i < 5 && M && !bOk; ++i) bOk = M->GetSearchPoint(U->Team, Dest);
		if (!bOk) return EStateTreeRunStatus::Failed;
		U->SetDebugLabel(TEXT("Patrol"));
	}
	if (!MoveTo(D.AIController, Dest, D.AcceptanceRadius)) return EStateTreeRunStatus::Failed;
	D.bStarted = true;
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBattlePatrolTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	D.Elapsed += DeltaTime;
	if (!D.AIController || !UnitOf(D.AIController) || !UnitOf(D.AIController)->IsAlive()) return EStateTreeRunStatus::Failed;
	if (D.AIController->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		return EStateTreeRunStatus::Succeeded; // llego o la ruta termino
	}
	return D.Elapsed >= D.Timeout ? EStateTreeRunStatus::Failed : EStateTreeRunStatus::Running;
}

void FBattlePatrolTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	if (D.bSearchLastKnown)
	{
		// La busqueda es acotada: al terminar (llegada o timeout) se olvida la ultima posicion.
		if (ABattleAIController* C = BCtl(D.AIController)) if (!C->HasTarget()) C->ClearLastKnown();
	}
	if (D.AIController) D.AIController->StopMovement();
}

// =============================================================================================
// Decide (Markov)
// =============================================================================================
// Revisa precondiciones, aplica modificadores y elige la siguiente tactica con Markov.
FBattleDecideTask::FBattleDecideTask() { bShouldCallTick = true; bShouldCopyBoundPropertiesOnTick = false; }

EStateTreeRunStatus FBattleDecideTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	D.Elapsed = 0.f;
	ABattleUnit* U = UnitOf(D.AIController);
	ABattleAIController* C = BCtl(D.AIController);
	if (!U || !C || !U->IsAlive()) { D.NextTacticalState = EBattleTactic::None; return EStateTreeRunStatus::Failed; }
	U->SetDebugLabel(TEXT("Decide"));
	if (D.AIController) D.AIController->StopMovement();

	ABattleManager* M = ABattleManager::Get(U->GetWorld());
	const double Now = U->GetWorld()->GetTimeSeconds();
	const bool bQueryReady = Now >= U->NextQueryTime && C->HasThreatSnapshot();
	ABattleUnit* T = C->GetTarget();
	const EBattleArchetype A = U->Archetype;

	// Precondiciones por accion (estilo GOAP ligero). Indices = columnas Markov.
	bool Eligible[3] = { false, false, false };
	EBattleTactic Forced = EBattleTactic::None;
	FString Why;
	switch (A)
	{
	case EBattleArchetype::Melee:
		Eligible[0] = T && T->IsAlive();
		Eligible[1] = bQueryReady && M && M->FlankQuery;
		Eligible[2] = bQueryReady && M && M->RetreatQuery;
		break;
	case EBattleArchetype::Ranged:
		if (T && U->Stats.Magazine > 0 && U->Ammo <= 0) { Forced = EBattleTactic::Reload; break; } // obligatoria, no Markov
		{
			const float Dist = T ? U->EdgeDistanceTo(T) : 0.f;
			const bool bShotPossible = T && Dist >= U->Stats.MinRange && Dist <= U->Stats.MaxRange && U->HasClearShot(T);
			Eligible[0] = bShotPossible;
			Eligible[1] = bQueryReady && M && M->FlankQuery;
			Eligible[2] = bQueryReady && M && M->CoverQuery;
		}
		break;
	default: // Healer
		Eligible[0] = D.WoundedAlly && D.WoundedAlly->IsAlive() && D.WoundedAlly->GetHealthNormalized() < 0.999f;
		Eligible[1] = M && M->FindEscortAlly(U, 3000.f) != nullptr;
		Eligible[2] = bQueryReady && T && M && M->RetreatQuery;
		break;
	}

	if (Forced != EBattleTactic::None)
	{
		D.NextTacticalState = Forced;
		U->LastRoll = -1.f;
		U->LastMarkovNote = TEXT("Forced: ") + FString(BattleNames::TacticName(Forced));
		return EStateTreeRunStatus::Running;
	}

	// Modificadores: salud critica propia (defensa >= 0.8) > curar a aliado critico.
	int32 Boost = INDEX_NONE;
	if (U->IsCriticalHealth()) Boost = 2;
	else if (A == EBattleArchetype::Healer && D.WoundedAlly && D.AllyHealthNormalized < U->CriticalHealthFraction) Boost = 0;

	float Row[3];
	FString Src;
	FBattleMarkov::GetRow(M ? M->GetMarkovTable(A) : nullptr, A, U->CurrentTactic, Row, &Src);
	const FBattleMarkovResult R = FBattleMarkov::Sample(Row, Eligible, Boost, D.CriticalBoost, FMath::FRand()); // UNA muestra por decision
	for (int32 i = 0; i < 3; ++i) { U->LastRow[i] = Row[i]; U->LastEffective[i] = R.Effective[i]; }
	U->LastRoll = R.Roll;
	U->LastMarkovNote = R.Note + TEXT("[") + Src + TEXT("]");

	if (R.bValid)
	{
		D.NextTacticalState = BattleNames::MarkovOption(A, R.Index);
	}
	else
	{
		// Fallback determinista sin bucle instantaneo: reposicionar si hay amenaza, si no esperar.
		D.NextTacticalState = (A != EBattleArchetype::Healer && T) ? EBattleTactic::Pursue : EBattleTactic::None;
		U->LastMarkovNote += TEXT(" fallback");
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBattleDecideTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	D.Elapsed += DeltaTime;
	return D.Elapsed >= D.MinDecisionInterval ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}

void FBattleDecideTask::ExitState(FStateTreeExecutionContext&, const FStateTreeTransitionResult&) const {}

// =============================================================================================
// Acciones
// =============================================================================================
// Ejecuta atacar, disparar, curar, recargar, escoltar o perseguir.
FBattleActionTask::FBattleActionTask() { bShouldCallTick = true; bShouldCopyBoundPropertiesOnTick = true; }

EStateTreeRunStatus FBattleActionTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	D.Elapsed = 0.f; D.RepathAcc = 99.f; D.WindupLeft = -1.f; D.bWindup = false; D.CheckAcc = 1.f;
	ABattleUnit* U = UnitOf(D.AIController);
	if (!U || !U->IsAlive() || U->IsStunned()) return EStateTreeRunStatus::Failed;
	D.Epoch = U->InterruptEpoch;

	switch (D.Kind)
	{
	case EBattleActionKind::Heal: D.Victim = D.WoundedAlly; break;
	case EBattleActionKind::Escort:
		if (ABattleManager* M = ABattleManager::Get(U->GetWorld())) D.Victim = M->FindEscortAlly(U, 3000.f);
		break;
	case EBattleActionKind::Reload: break;
	default: D.Victim = D.TargetEnemy; break;
	}
	if (D.Kind != EBattleActionKind::Reload && !D.Victim.IsValid()) return EStateTreeRunStatus::Failed;

	// Se registra el estado tactico solo si la entrada fue correcta.
	switch (D.Kind)
	{
	case EBattleActionKind::Attack: U->CurrentTactic = EBattleTactic::Attack; U->SetDebugLabel(TEXT("Attack")); break;
	case EBattleActionKind::Shoot: U->CurrentTactic = EBattleTactic::Shoot; U->SetDebugLabel(TEXT("Shoot")); break;
	case EBattleActionKind::Heal: U->CurrentTactic = EBattleTactic::Heal; U->SetDebugLabel(TEXT("Heal")); break;
	case EBattleActionKind::Escort: U->CurrentTactic = EBattleTactic::Escort; U->SetDebugLabel(TEXT("Escort")); break;
	case EBattleActionKind::Reload:
		U->CurrentTactic = EBattleTactic::Reload; U->SetDebugLabel(TEXT("Reload"));
		D.AIController->StopMovement();
		D.WindupLeft = U->Stats.ReloadTime;
		U->SetTelegraph(true);
		break;
	default: U->SetDebugLabel(TEXT("Pursue")); break;
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBattleActionTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	ABattleUnit* U = UnitOf(D.AIController);
	if (!U || !U->IsAlive()) return EStateTreeRunStatus::Failed;
	D.Elapsed += DeltaTime;

	// Interrupcion (Stun/Muerte): no hay efectos tardios.
	if (U->IsStunned() || U->InterruptEpoch != D.Epoch)
	{
		if (D.bWindup || D.Kind == EBattleActionKind::Reload) U->SetTelegraph(false);
		D.bWindup = false;
		return EStateTreeRunStatus::Failed;
	}
	if (D.Elapsed >= D.Timeout && D.Kind != EBattleActionKind::Reload && D.Kind != EBattleActionKind::Escort)
	{
		return EStateTreeRunStatus::Failed;
	}

	ABattleUnit* V = D.Victim.Get();
	if (D.Kind == EBattleActionKind::Reload)
	{
		D.WindupLeft -= DeltaTime;
		if (D.WindupLeft <= 0.f) { U->SetTelegraph(false); U->FinishReload(); return EStateTreeRunStatus::Succeeded; }
		return EStateTreeRunStatus::Running;
	}
	if (!V || !V->IsAlive()) return EStateTreeRunStatus::Failed;

	D.RepathAcc += DeltaTime;
	// Las validaciones con trazas (alcance/vision/tiro) se hacen a 10 Hz, no cada frame; la anticipacion si corre cada tick.
	if (!D.bWindup && D.Kind != EBattleActionKind::Escort)
	{
		D.CheckAcc += DeltaTime;
		if (D.CheckAcc < 0.1f) return EStateTreeRunStatus::Running;
		D.CheckAcc = 0.f;
	}
	const float Edge = U->EdgeDistanceTo(V);

	switch (D.Kind)
	{
	case EBattleActionKind::Attack:
	{
		if (D.bWindup)
		{
			D.WindupLeft -= DeltaTime;
			if (D.WindupLeft <= 0.f)
			{
				U->SetTelegraph(false);
				D.bWindup = false;
				return U->ApplyStrike(V) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed; // revalida al impacto
			}
			return EStateTreeRunStatus::Running;
		}
		FString Why;
		if (U->CanStrike(V, &Why))
		{
			D.AIController->StopMovement();
			FaceTarget(U, V);
			D.bWindup = true; D.WindupLeft = U->Stats.Windup;
			U->SetTelegraph(true);
		}
		else if (Why == TEXT("cooldown") && Edge <= U->Stats.MaxRange) { D.AIController->StopMovement(); FaceTarget(U, V); }
		else if (D.RepathAcc >= 0.3f)
		{
			D.RepathAcc = 0.f;
			MoveTo(D.AIController, V->GetActorLocation(), FMath::Max(10.f, U->Stats.MaxRange * 0.6f));
		}
		return EStateTreeRunStatus::Running;
	}
	case EBattleActionKind::Shoot:
	{
		FString Why;
		if (U->CanShoot(V, &Why))
		{
			D.AIController->StopMovement();
			FaceTarget(U, V);
			return U->ApplyShot(V) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
		}
		if (Why == TEXT("cooldown")) { D.AIController->StopMovement(); FaceTarget(U, V); return EStateTreeRunStatus::Running; }
		return EStateTreeRunStatus::Failed; // sin municion / bloqueado / fuera de rango: volver a decidir
	}
	case EBattleActionKind::Heal:
	{
		if (V->GetHealthNormalized() >= 0.999f) return EStateTreeRunStatus::Failed;
		if (D.bWindup)
		{
			D.WindupLeft -= DeltaTime;
			if (D.WindupLeft <= 0.f)
			{
				U->SetTelegraph(false);
				D.bWindup = false;
				return U->ApplyHeal(V) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
			}
			return EStateTreeRunStatus::Running;
		}
		FString Why;
		if (U->CanHeal(V, &Why))
		{
			D.AIController->StopMovement();
			FaceTarget(U, V);
			D.bWindup = true; D.WindupLeft = U->Stats.Windup;
			U->SetTelegraph(true);
		}
		else if (Why == TEXT("cooldown")) { D.AIController->StopMovement(); }
		else if (D.RepathAcc >= 0.3f)
		{
			D.RepathAcc = 0.f;
			MoveTo(D.AIController, V->GetActorLocation(), FMath::Max(10.f, U->Stats.MaxRange * 0.6f));
		}
		return EStateTreeRunStatus::Running;
	}
	case EBattleActionKind::Escort:
	{
		if (Edge > 500.f)
		{
			if (D.RepathAcc >= 0.4f) { D.RepathAcc = 0.f; MoveTo(D.AIController, V->GetActorLocation(), 350.f); }
		}
		else if (Edge < 250.f)
		{
			if (D.RepathAcc >= 0.5f) { D.RepathAcc = 0.f; MoveTo(D.AIController, AwayPoint(U->GetActorLocation(), V->GetActorLocation(), 250.f), 40.f); }
		}
		else D.AIController->StopMovement();
		return D.Elapsed >= 3.f ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
	}
	case EBattleActionKind::Pursue:
	default:
	{
		// Reposicionarse hasta tener alcance / tiro limpio (tirador) o contacto (melee).
		const bool bRanged = U->Archetype == EBattleArchetype::Ranged;
		if (bRanged)
		{
			if (Edge >= U->Stats.MinRange && Edge <= U->Stats.MaxRange * 0.9f && U->HasClearShot(V)) return EStateTreeRunStatus::Succeeded;
			if (D.RepathAcc >= 0.4f)
			{
				D.RepathAcc = 0.f;
				if (Edge < U->Stats.MinRange) MoveTo(D.AIController, AwayPoint(U->GetActorLocation(), V->GetActorLocation(), 500.f), 50.f);
				else MoveTo(D.AIController, V->GetActorLocation(), U->Stats.MaxRange * 0.5f);
			}
		}
		else
		{
			if (Edge <= U->Stats.MaxRange * 0.9f) return EStateTreeRunStatus::Succeeded;
			if (D.RepathAcc >= 0.4f) { D.RepathAcc = 0.f; MoveTo(D.AIController, V->GetActorLocation(), 30.f); }
		}
		return D.Elapsed >= 3.f ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
	}
	}
}

void FBattleActionTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	if (ABattleUnit* U = UnitOf(D.AIController)) { if (D.bWindup || D.Kind == EBattleActionKind::Reload) U->SetTelegraph(false); }
	D.bWindup = false;
	D.Victim.Reset();
	if (D.AIController) D.AIController->StopMovement();
}

// =============================================================================================
// EQS tactica
// =============================================================================================
namespace
{
	void CancelQuery(FBattleQueryData& D)
	{
		if (D.Pending)
		{
			D.Pending->bActive = false; // invalida el callback antes de abortar
			if (!D.Pending->bFinished && D.RequestId != INDEX_NONE && D.QueryManager.IsValid()) D.QueryManager->AbortQuery(D.RequestId);
		}
		D.RequestId = INDEX_NONE;
		D.Pending.Reset();
		D.QueryManager.Reset();
	}
}

// Lanza una consulta EQS (flanqueo, cobertura o retirada) y publica el mejor punto.
FBattleQueryTask::FBattleQueryTask() { bShouldCallTick = true; bShouldCopyBoundPropertiesOnTick = false; bShouldCopyBoundPropertiesOnExitState = false; }

EStateTreeRunStatus FBattleQueryTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	CancelQuery(D);
	D.Elapsed = 0.f;
	D.HasBestLocation = false;                       // se reinicia al comenzar
	D.BestLocation = FAISystem::InvalidLocation;
	ABattleUnit* U = UnitOf(D.AIController);
	ABattleAIController* C = BCtl(D.AIController);
	ABattleManager* M = U ? ABattleManager::Get(U->GetWorld()) : nullptr;
	if (!U || !C || !M || !U->IsAlive()) return EStateTreeRunStatus::Failed;

	UEnvQuery* Q = D.Kind == EBattleQueryKind::Flank ? M->FlankQuery.Get() : (D.Kind == EBattleQueryKind::Cover ? M->CoverQuery.Get() : M->RetreatQuery.Get());
	const double Now = U->GetWorld()->GetTimeSeconds();
	if (!Q || Now < U->NextQueryTime || !C->HasThreatSnapshot()) return EStateTreeRunStatus::Failed;
	UEnvQueryManager* QM = UEnvQueryManager::GetCurrent(U->GetWorld());
	if (!QM) return EStateTreeRunStatus::Failed;

	C->CaptureThreatSnapshot(); // el contexto usa este snapshot, no la referencia viva
	D.QueryManager = QM;
	D.QueryPawn = U;
	D.Pending = MakeShared<FBattleQueryPending>();
	TWeakPtr<FBattleQueryPending> Weak = D.Pending;
	const TWeakObjectPtr<ABattleUnit> WU = U;
	FEnvQueryRequest Request(Q, U);
	D.RequestId = Request.Execute(EEnvQueryRunMode::SingleResult, FQueryFinishedSignature::CreateLambda([Weak, WU](TSharedPtr<FEnvQueryResult> Result)
	{
		TSharedPtr<FBattleQueryPending> P = Weak.Pin();
		if (!P || !P->bActive || !WU.IsValid() || !WU->IsAlive()) return; // callback viejo: ignorar
		P->bFinished = true;
		if (Result && Result->IsSuccessful() && Result->Items.Num() > 0)
		{
			const FVector L = Result->GetItemAsLocation(0);
			if (!L.ContainsNaN() && FAISystem::IsValidLocation(L)) { P->Location = L; P->bSucceeded = true; }
		}
	}));
	if (D.RequestId == INDEX_NONE) { CancelQuery(D); return EStateTreeRunStatus::Failed; }
	U->CurrentTactic = D.Kind == EBattleQueryKind::Flank ? EBattleTactic::Flank : (D.Kind == EBattleQueryKind::Cover ? EBattleTactic::Cover : EBattleTactic::Retreat);
	U->SetDebugLabel(FString::Printf(TEXT("EQS %s"), BattleNames::TacticName(U->CurrentTactic)));
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBattleQueryTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	ABattleUnit* U = UnitOf(D.AIController);
	if (!U || !U->IsAlive() || !D.Pending) { CancelQuery(D); return EStateTreeRunStatus::Failed; }
	D.Elapsed += DeltaTime;
	const double Now = U->GetWorld()->GetTimeSeconds();
	if (!D.Pending->bFinished)
	{
		if (D.Elapsed >= D.Timeout) { U->NextQueryTime = Now + D.FailureCooldown; CancelQuery(D); return EStateTreeRunStatus::Failed; }
		return EStateTreeRunStatus::Running;
	}
	if (D.Pending->bSucceeded)
	{
		if (!D.HasBestLocation)
		{
			D.BestLocation = D.Pending->Location;
			D.HasBestLocation = true;
			U->NextQueryTime = Now + D.SuccessCooldown;
		}
		// Se mantiene "Running" para que el estado no termine antes de que la Task de movimiento consuma el resultado.
		return EStateTreeRunStatus::Running;
	}
	U->NextQueryTime = Now + D.FailureCooldown; // sin puntos: fallo controlado + cooldown
	CancelQuery(D);
	return EStateTreeRunStatus::Failed;
}

void FBattleQueryTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& D = Context.GetInstanceData(*this);
	CancelQuery(D);
	D.HasBestLocation = false;
}
