// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/GE_Sprint.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UGE_Sprint::UGE_Sprint()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	
	FGameplayTag SprintTag = FGameplayTag::RequestGameplayTag(FName("State.Movement.Sprinting"));
	ActivationOwnedTags.AddTag(SprintTag);
}

bool UGE_Sprint::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	
	const ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!Character || Character->GetCharacterMovement()->IsFalling())
	{
		return false;
	}
	return true;
}

void UGE_Sprint::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ACharacter* Character = Cast<ACharacter>(
		ActorInfo->AvatarActor.Get());

	if (!Character)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	Character->GetCharacterMovement()->MaxWalkSpeed = 900.0f;
}

void UGE_Sprint::EndAbility(const FGameplayAbilitySpecHandle SpecHandle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateAbility, bool bWasCanceled)
{
	ACharacter* Character = Cast<ACharacter>(
		ActorInfo->AvatarActor.Get());

	if (Character)
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = 600.0f;
	}

	Super::EndAbility(SpecHandle, ActorInfo, ActivationInfo, bReplicateAbility, bWasCanceled);
}
