#include "Online/OnlineCueNotify_Impact.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"
#include "Engine/Engine.h"

bool UOnlineCueNotify_Impact::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	UWorld* World = MyTarget ? MyTarget->GetWorld() : nullptr;
	if (!World) return false;

	// Cuando el cue viene de un GameplayEffect el punto exacto va en el HitResult del contexto
	FVector Location = Parameters.Location;
	FVector Normal = Parameters.Normal;
	if (const FHitResult* Hit = Parameters.EffectContext.GetHitResult())
	{
		Location = Hit->ImpactPoint;
		Normal = Hit->ImpactNormal;
	}
	else if (Location.IsNearlyZero())
	{
		Location = MyTarget->GetActorLocation();
	}

	if (ImpactVFX)
	{
		UNiagaraComponent* VFX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ImpactVFX, Location, Normal.Rotation(), VFXScale);
		if (VFX)
		{
			// Por si el sistema es en bucle: se apaga a los 1.5 s
			FTimerHandle Handle;
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(VFX, [VFX]() { VFX->Deactivate(); }), 1.5f, false);
		}
	}

	if (ImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(World, ImpactSound, Location, SoundVolume, SoundPitch);
	}

	if (!FloatingText.IsEmpty())
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Orange, FloatingText, true, FVector2D(2.5f, 2.5f));
		}
		DrawDebugString(World, Location + FVector(0.0f, 0.0f, 40.0f), FloatingText, nullptr, FColor::Orange, 1.5f, true, 1.5f);
	}

	return true;
}
