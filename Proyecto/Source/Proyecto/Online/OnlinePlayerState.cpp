// Fill out your copyright notice in the Description page of Project Settings.


#include "Online/OnlinePlayerState.h"
#include "Online/UOnlineAttributeSet.h"

AOnlinePlayerState::AOnlinePlayerState()
{
	bReplicates = true;
	SetNetUpdateFrequency(100.0f);
	
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	
	AttributeSet = CreateDefaultSubobject<UUOnlineAttributeSet>(TEXT("OnlineAttributeSet"));
	
	AbilitySystemComponent->SetIsReplicated(true);
	
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
}

UAbilitySystemComponent* AOnlinePlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
