// Fill out your copyright notice in the Description page of Project Settings.


#include "GA_Melee.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"

UGA_Melee::UGA_Melee()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	
	FGameplayTag InCombatTag = FGameplayTag::RequestGameplayTag(FName("State.Combat.InCombat"));
	ActivationOwnedTags.AddTag(InCombatTag);
}

void UGA_Melee::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, 
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	UAbilityTask_WaitGameplayEvent* WaitEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, FGameplayTag::RequestGameplayTag(FName("Event.Montage.MeleeHit")), 
		nullptr, 
		false, 
		false);
	
	if (WaitEventTask)
	{
		WaitEventTask->EventReceived.AddDynamic(this, &UGA_Melee::OnEventReceived);
		WaitEventTask->ReadyForActivation();
	}
	
	UAbilityTask_PlayMontageAndWait* PlayMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, MeleeMontage, 1.0f);
	
	if (PlayMontageTask)
	{
		PlayMontageTask->OnCompleted.AddDynamic(this, &UGA_Melee::OnMontageCompleted);
		PlayMontageTask->OnInterrupted.AddDynamic(this, &UGA_Melee::OnMontageInterrupted);
		PlayMontageTask->OnBlendOut.AddDynamic(this, &UGA_Melee::OnMontageInterrupted);
		PlayMontageTask->ReadyForActivation();
	}
}

void UGA_Melee::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_Melee::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGA_Melee::OnEventReceived(FGameplayEventData Payload)
{
	// El dano solo se calcula en el servidor
	if (!HasAuthority(&CurrentActivationInfo)) return;
	
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!AvatarActor || !SourceASC || !DamageEffectClass) return;
	
	FVector Start;
	FRotator ViewRotation;
	AvatarActor->GetActorEyesViewPoint(Start, ViewRotation);
	const FVector End = Start + ViewRotation.Vector() * MeleeRange;
	
	// Se busca por tipo de objeto: la capsula del Pawn ignora el canal Visibility
	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(AvatarActor);
	const bool bHit = GetWorld()->SweepSingleByObjectType(HitResult, Start, End, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(MeleeRadius), QueryParams);
	
	AActor* Victim = bHit ? HitResult.GetActor() : nullptr;
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Victim);
	if (!TargetASC) return;
	
	// Golpe critico: atacante y victima miran hacia el mismo lado (golpe por la espalda)
	const FVector ToVictim = (Victim->GetActorLocation() - AvatarActor->GetActorLocation()).GetSafeNormal2D();
	const float BackDot = FVector::DotProduct(Victim->GetActorForwardVector().GetSafeNormal2D(), ToVictim);
	const bool bCritical = CriticalEffectClass && BackDot > CriticalBackThreshold;
	UE_LOG(LogTemp, Log, TEXT("Melee a %s: espalda=%.2f (minimo %.2f) critico=%d"), *Victim->GetName(), BackDot, CriticalBackThreshold, bCritical);
	
	FGameplayEffectContextHandle EffectContext = SourceASC->MakeEffectContext();
	EffectContext.AddSourceObject(AvatarActor);
	EffectContext.AddHitResult(HitResult);
	
	FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(
		bCritical ? CriticalEffectClass : DamageEffectClass, GetAbilityLevel(), EffectContext);
	if (!SpecHandle.IsValid()) return;
	
	if (bCritical)
	{
		SpecHandle.Data->AddDynamicAssetTag(FGameplayTag::RequestGameplayTag(FName("Effect.Damage.Critical")));
	}
	SpecHandle.Data->SetSetByCallerMagnitude(FGameplayTag::RequestGameplayTag(FName("Data.Damage")),
		bCritical ? MeleeDamage * CriticalMultiplier : MeleeDamage);
	SourceASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
}
