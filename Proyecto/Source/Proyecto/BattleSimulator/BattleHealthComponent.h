#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BattleHealthComponent.generated.h"

class UBattleHealthComponent;
DECLARE_MULTICAST_DELEGATE_OneParam(FBattleHealthChanged, UBattleHealthComponent*);
DECLARE_MULTICAST_DELEGATE_OneParam(FBattleDied, UBattleHealthComponent*);

/** Un unico camino de aplicacion de dano/curacion/muerte, protegido contra duplicados. */
UCLASS(ClassGroup = (Battle), meta = (BlueprintSpawnableComponent))
class PROYECTO_API UBattleHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBattleHealthComponent();

	UFUNCTION(BlueprintCallable, Category = "Battle|Health")
	void InitHealth(float InMaxHealth);

	/** Devuelve el dano realmente aplicado (0 si ya esta muerto o el valor es invalido). */
	float ApplyDamage(float Amount);
	/** Devuelve la curacion realmente aplicada. */
	float ApplyHeal(float Amount);

	UFUNCTION(BlueprintPure, Category = "Battle|Health")
	float GetHealthNormalized() const { return MaxHealth > KINDA_SMALL_NUMBER ? FMath::Clamp(CurrentHealth / MaxHealth, 0.f, 1.f) : 0.f; }
	UFUNCTION(BlueprintPure, Category = "Battle|Health")
	float GetCurrentHealth() const { return CurrentHealth; }
	UFUNCTION(BlueprintPure, Category = "Battle|Health")
	float GetMaxHealth() const { return MaxHealth; }
	UFUNCTION(BlueprintPure, Category = "Battle|Health")
	bool IsDead() const { return bDead; }

	FBattleHealthChanged OnHealthChanged;
	FBattleDied OnDied;

private:
	UPROPERTY(VisibleAnywhere, Category = "Battle|Health") float MaxHealth = 100.f;
	UPROPERTY(VisibleAnywhere, Category = "Battle|Health") float CurrentHealth = 100.f;
	bool bDead = false;
};
