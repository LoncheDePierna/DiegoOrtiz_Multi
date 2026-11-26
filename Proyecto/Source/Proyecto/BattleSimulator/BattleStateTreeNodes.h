#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "StateTreeEvaluatorBase.h"
#include "StateTreeConditionBase.h"
#include "BattleSimulator/BattleTypes.h"
#include "BattleStateTreeNodes.generated.h"

class AAIController;
class ABattleUnit;
class UEnvQuery;

class UEnvQueryManager;

struct FBattleQueryPending { bool bActive = true; bool bFinished = false; bool bSucceeded = false; FVector Location = FVector::ZeroVector; };

UENUM(BlueprintType)
enum class EBattleQueryKind : uint8 { Flank, Cover, Retreat };

// =============================================================================================
// Evaluator: contexto desacoplado por agente. Eventos -> campos cacheados; derivados a 5 Hz; aliados a 2 Hz.
// =============================================================================================
USTRUCT()
struct PROYECTO_API FBattleContextEvaluatorData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Output") TObjectPtr<ABattleUnit> ControlledUnit = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Output") EBattleTeam Team = EBattleTeam::Blue;
	UPROPERTY(VisibleAnywhere, Category = "Output") EBattleArchetype Archetype = EBattleArchetype::Melee;
	UPROPERTY(VisibleAnywhere, Category = "Output") TObjectPtr<ABattleUnit> TargetEnemy = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool HasTarget = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool HasLineOfSight = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") FVector LastKnownEnemyLocation = FVector::ZeroVector;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool HasLastKnown = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") float DistanceToTarget = 0.f;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool InAttackRange = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") float HealthNormalized = 1.f;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool IsCriticalHealth = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") int32 Ammo = 0;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool NeedsReload = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") TObjectPtr<ABattleUnit> WoundedAlly = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool HasWoundedAlly = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") float AllyHealthNormalized = 1.f;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool CanHeal = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool IsStunned = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool IsDead = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") bool InCombat = false;
	UPROPERTY(VisibleAnywhere, Category = "Output") EBattleTactic CurrentTacticalState = EBattleTactic::None;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s")) float FastInterval = 0.2f;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s")) float SlowInterval = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "cm")) float AllyRadius = 2000.f;

	float FastAcc = 0.f;
	float SlowAcc = 0.f;
};

USTRUCT(meta = (DisplayName = "Battle Context Evaluator"))
struct PROYECTO_API FBattleContextEvaluator : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FBattleContextEvaluatorData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual void TreeStart(FStateTreeExecutionContext& Context) const override;
	virtual void Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

// =============================================================================================
// Condiciones
// =============================================================================================
USTRUCT()
struct PROYECTO_API FBattleFlagConditionData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Input") bool bValue = false;
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bExpected = true;
};

USTRUCT(meta = (DisplayName = "Battle Flag Is"))
struct PROYECTO_API FBattleFlagCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FBattleFlagConditionData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

USTRUCT()
struct PROYECTO_API FBattleTacticConditionData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Input") EBattleTactic Value = EBattleTactic::None;
	UPROPERTY(EditAnywhere, Category = "Parameter") EBattleTactic Expected = EBattleTactic::None;
};

USTRUCT(meta = (DisplayName = "Battle Tactic Is"))
struct PROYECTO_API FBattleTacticCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FBattleTacticConditionData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

// =============================================================================================
// Tasks
// =============================================================================================

/** Datos base: todas las tasks reciben el AIController por contexto. */
#define BATTLE_TASK_BODY(StructName, DataName) \
	using FInstanceDataType = DataName; \
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); } \
	StructName(); \
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override; \
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override; \
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;

// --- Initialize / Idle ---
USTRUCT()
struct PROYECTO_API FBattleWaitData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") float Duration = 1.f;
	UPROPERTY(EditAnywhere, Category = "Parameter") float RandomDeviation = 0.f;
	UPROPERTY(EditAnywhere, Category = "Parameter") FString Label = TEXT("Idle");
	float Remaining = 0.f;
};
USTRUCT(meta = (DisplayName = "Battle Wait"))
struct PROYECTO_API FBattleWaitTask : public FStateTreeTaskCommonBase { GENERATED_BODY() BATTLE_TASK_BODY(FBattleWaitTask, FBattleWaitData) };

// --- Dead / Stun ---
USTRUCT()
struct PROYECTO_API FBattleHoldData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bFinishWhenNotStunned = false;
	UPROPERTY(EditAnywhere, Category = "Parameter") FString Label = TEXT("Dead");
};
USTRUCT(meta = (DisplayName = "Battle Dead/Stun Hold"))
struct PROYECTO_API FBattleHoldTask : public FStateTreeTaskCommonBase { GENERATED_BODY() BATTLE_TASK_BODY(FBattleHoldTask, FBattleHoldData) };

// --- Patrol / Search ---
USTRUCT()
struct PROYECTO_API FBattleMoveData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bSearchLastKnown = false; // true: Search; false: Patrol
	UPROPERTY(EditAnywhere, Category = "Parameter") float AcceptanceRadius = 100.f;
	UPROPERTY(EditAnywhere, Category = "Parameter") float Timeout = 12.f;
	float Elapsed = 0.f;
	bool bStarted = false;
};
USTRUCT(meta = (DisplayName = "Battle Patrol / Search"))
struct PROYECTO_API FBattlePatrolTask : public FStateTreeTaskCommonBase { GENERATED_BODY() BATTLE_TASK_BODY(FBattlePatrolTask, FBattleMoveData) };

// --- Decide (Markov) ---
USTRUCT()
struct PROYECTO_API FBattleDecideData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;
	UPROPERTY(EditAnywhere, Category = "Input") TObjectPtr<ABattleUnit> TargetEnemy = nullptr;
	UPROPERTY(EditAnywhere, Category = "Input") bool HasTarget = false;
	UPROPERTY(EditAnywhere, Category = "Input") TObjectPtr<ABattleUnit> WoundedAlly = nullptr;
	UPROPERTY(EditAnywhere, Category = "Input") float AllyHealthNormalized = 1.f;
	UPROPERTY(EditAnywhere, Category = "Input") float HealthNormalized = 1.f;
	UPROPERTY(EditAnywhere, Category = "Input") bool IsCriticalHealth = false;
	UPROPERTY(EditAnywhere, Category = "Input") int32 Ammo = 0;
	UPROPERTY(EditAnywhere, Category = "Output") EBattleTactic NextTacticalState = EBattleTactic::None;
	UPROPERTY(EditAnywhere, Category = "Parameter") float MinDecisionInterval = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Parameter") float CriticalBoost = 0.8f;
	float Elapsed = 0.f;
};
USTRUCT(meta = (DisplayName = "Battle Decide (Markov)"))
struct PROYECTO_API FBattleDecideTask : public FStateTreeTaskCommonBase { GENERATED_BODY() BATTLE_TASK_BODY(FBattleDecideTask, FBattleDecideData) };

// --- Acciones: Attack / Shoot / Reload / Heal / Escort / Pursue ---
UENUM()
enum class EBattleActionKind : uint8 { Attack, Shoot, Reload, Heal, Escort, Pursue };

USTRUCT()
struct PROYECTO_API FBattleActionData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") EBattleActionKind Kind = EBattleActionKind::Attack;
	UPROPERTY(EditAnywhere, Category = "Input", meta = (Optional)) TObjectPtr<ABattleUnit> TargetEnemy = nullptr;
	UPROPERTY(EditAnywhere, Category = "Input", meta = (Optional)) TObjectPtr<ABattleUnit> WoundedAlly = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") float Timeout = 6.f;

	TWeakObjectPtr<ABattleUnit> Victim;
	float Elapsed = 0.f;
	float RepathAcc = 0.f;
	float WindupLeft = -1.f;
	float CheckAcc = 0.f;
	int32 Epoch = 0;
	bool bWindup = false;
};
USTRUCT(meta = (DisplayName = "Battle Action (Attack/Shoot/Reload/Heal/Escort/Pursue)"))
struct PROYECTO_API FBattleActionTask : public FStateTreeTaskCommonBase { GENERATED_BODY() BATTLE_TASK_BODY(FBattleActionTask, FBattleActionData) };

// --- Consulta EQS tactica (Flank/Cover/Retreat) ---
USTRUCT()
struct PROYECTO_API FBattleQueryData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") EBattleQueryKind Kind = EBattleQueryKind::Flank;
	UPROPERTY(EditAnywhere, Category = "Parameter") float Timeout = 3.f;
	UPROPERTY(EditAnywhere, Category = "Parameter") float SuccessCooldown = 1.f;
	UPROPERTY(EditAnywhere, Category = "Parameter") float FailureCooldown = 2.f;
	UPROPERTY(EditAnywhere, Category = "Output") FVector BestLocation = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Output") bool HasBestLocation = false;

	TSharedPtr<FBattleQueryPending> Pending;
	TWeakObjectPtr<UEnvQueryManager> QueryManager;
	TWeakObjectPtr<APawn> QueryPawn;
	int32 RequestId = INDEX_NONE;
	float Elapsed = 0.f;
};
USTRUCT(meta = (DisplayName = "Battle EQS Query"))
struct PROYECTO_API FBattleQueryTask : public FStateTreeTaskCommonBase { GENERATED_BODY() BATTLE_TASK_BODY(FBattleQueryTask, FBattleQueryData) };
