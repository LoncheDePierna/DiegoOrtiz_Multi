#include "BattleSimulator/BattleHealthComponent.h"

// Componente de salud: solo reacciona a eventos, no usa Tick.
UBattleHealthComponent::UBattleHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

// Inicializa la vida al maximo.
void UBattleHealthComponent::InitHealth(float InMaxHealth)
{
	MaxHealth = FMath::Max(1.f, InMaxHealth);
	CurrentHealth = MaxHealth;
	bDead = false;
	OnHealthChanged.Broadcast(this);
}

// Resta vida, avisa el cambio y dispara la muerte una sola vez. Devuelve el dano aplicado.
float UBattleHealthComponent::ApplyDamage(float Amount)
{
	if (bDead || !FMath::IsFinite(Amount) || Amount <= 0.f) return 0.f;
	const float Applied = FMath::Min(Amount, CurrentHealth);
	CurrentHealth = FMath::Max(0.f, CurrentHealth - Amount);
	OnHealthChanged.Broadcast(this);
	if (CurrentHealth <= 0.f && !bDead)
	{
		bDead = true;
		OnDied.Broadcast(this);
	}
	return Applied;
}

// Cura sin pasar del maximo (no revive muertos). Devuelve lo curado.
float UBattleHealthComponent::ApplyHeal(float Amount)
{
	if (bDead || !FMath::IsFinite(Amount) || Amount <= 0.f) return 0.f;
	const float Before = CurrentHealth;
	CurrentHealth = FMath::Min(MaxHealth, CurrentHealth + Amount);
	if (CurrentHealth != Before) OnHealthChanged.Broadcast(this);
	return CurrentHealth - Before;
}
