#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GenericTeamAgentInterface.h"
#include "BattleSimulator/BattleTypes.h"
#include "BattleUnit.generated.h"

class UBattleHealthComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ABattleAIController;

DECLARE_MULTICAST_DELEGATE_OneParam(FBattleUnitSignature, class ABattleUnit*);

/** Tropa de combate. Contiene el contrato comun: equipo, arquetipo, salud, validacion de acciones y presentacion. */
UCLASS()
class PROYECTO_API ABattleUnit : public ACharacter, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	ABattleUnit();

	/** Debe llamarse antes de FinishSpawning (spawn diferido): asigna equipo y arquetipo antes de percepcion/IA. */
	void ConfigureUnit(EBattleTeam InTeam, EBattleArchetype InArchetype);

	// --- Identidad ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle") EBattleTeam Team = EBattleTeam::Blue;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle") EBattleArchetype Archetype = EBattleArchetype::Melee;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FBattleStats Stats;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle") TObjectPtr<UBattleHealthComponent> Health;

	// --- Reglas fijas editables ---
	UPROPERTY(EditAnywhere, Category = "Battle|Rules") float CriticalHealthFraction = 0.3f;
	UPROPERTY(EditAnywhere, Category = "Battle|Rules") float StunDuration = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Battle|Rules") float HitFlashDuration = 0.12f;
	UPROPERTY(EditAnywhere, Category = "Battle|Rules") int32 StunEveryNthHit = 3;
	UPROPERTY(EditAnywhere, Category = "Battle|Rules") float DeathLingerTime = 0.4f;

	// --- Estado de ejecucion ---
	int32 Ammo = 0;
	int32 InterruptEpoch = 0;   // Se incrementa con Stun/Muerte: invalida golpes/curas/recargas pendientes.
	double LastActionTime = -1000.0;
	double NextQueryTime = 0.0;   // Cooldown entre consultas EQS ordinarias (>= 1 s)
	EBattleTactic CurrentTactic = EBattleTactic::None;     // Ultimo estado tactico ejecutado (memoria Markov)
	FString ActionLabel = TEXT("Init");
	float LastRoll = -1.f;
	float LastRow[3] = { 0.f, 0.f, 0.f };
	float LastEffective[3] = { 0.f, 0.f, 0.f };
	FString LastMarkovNote;
	TWeakObjectPtr<AActor> DebugTarget;
	TWeakObjectPtr<ABattleUnit> DebugHealTarget;
	FBattleUnitSignature OnUnitDied;

	// --- Consultas ---
	bool IsAlive() const;
	bool IsStunned() const { return bStunned && IsAlive(); }
	float GetHealthNormalized() const;
	bool IsCriticalHealth() const { return GetHealthNormalized() < CriticalHealthFraction; }
	bool IsEnemyOf(const ABattleUnit* Other) const { return Other && Other != this && Other->Team != Team; }
	bool IsActionReady() const;
	float EdgeDistanceTo(const AActor* Other) const;
	/** Sin obstaculo de geometria entre ambos (visibilidad). */
	bool HasWorldLineOfSight(const AActor* Other) const;
	/** Disparo limpio: sin geometria ni otra unidad delante. */
	bool HasClearShot(const ABattleUnit* Target) const;

	// --- Acciones (cada una revalida al aplicar el efecto) ---
	bool CanStrike(const ABattleUnit* Target, FString* WhyNot = nullptr) const;
	bool CanShoot(const ABattleUnit* Target, FString* WhyNot = nullptr) const;
	bool CanHeal(const ABattleUnit* Target, FString* WhyNot = nullptr) const;
	bool ApplyStrike(ABattleUnit* Target);
	bool ApplyShot(ABattleUnit* Target);
	bool ApplyHeal(ABattleUnit* Target);
	void FinishReload();
	void SetTelegraph(bool bOn);

	float TakeBattleDamage(float Amount, ABattleUnit* Source);
	void SetDebugLabel(const FString& Label) { ActionLabel = Label; }

	// IGenericTeamAgentInterface
	virtual FGenericTeamId GetGenericTeamId() const override { return FGenericTeamId(Team == EBattleTeam::Blue ? 0 : 1); }

	ABattleAIController* GetBattleController() const;

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void Destroyed() override;

private:
	void BuildPresentation();
	void ApplyColors();
	void UpdateHealthBar();
	void HandleHealthChanged(UBattleHealthComponent* Comp);
	void HandleDied(UBattleHealthComponent* Comp);
	void EnterStun();
	void EndStun();
	void EndFlash();

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RingOuter;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RingInner;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RoleA;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RoleB;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BarBack;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BarFill;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> StunMark;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BodyMID;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingMID;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RoleMID;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BarMID;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StunMID;
	// Piezas decorativas (cabeza, piernas, manos, armas, escudo...) creadas en BuildPresentation.
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Extras;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> TeamPartMIDs;

	FVector BaseBodyScale = FVector::OneVector;
	bool bStunned = false;
	bool bDeadHandled = false;
	int32 HitCounter = 0;
	FTimerHandle StunTimer;
	FTimerHandle FlashTimer;
};
