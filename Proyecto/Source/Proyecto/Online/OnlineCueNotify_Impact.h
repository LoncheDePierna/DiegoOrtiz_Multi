#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "OnlineCueNotify_Impact.generated.h"

class UNiagaraSystem;
class USoundBase;

/** Particulas y sonido en el punto de impacto. Base de GCN_CombatImpact y GCN_CombatCritical. */
UCLASS(Blueprintable)
class PROYECTO_API UOnlineCueNotify_Impact : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<UNiagaraSystem> ImpactVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<USoundBase> ImpactSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	FVector VFXScale = FVector(1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	float SoundPitch = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.0"))
	float SoundVolume = 0.3f;

	/** Texto flotante opcional sobre el impacto */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	FString FloatingText;
};
