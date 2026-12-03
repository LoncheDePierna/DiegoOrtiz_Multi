// Fill out your copyright notice in the Description page of Project Settings.

#include "Actors/OnMUEWC.h"
#include "DrawDebugHelpers.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "kismet/GameplayStatics.h"

#include "DrawDebugHelpers.h"

#include "Data/WeaponData.h"
#include "Data/IAimSource.h"

// Sets default values for this component's properties
UOnMUEWC::UOnMUEWC()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}


void UOnMUEWC::TryStartFire()
{
		if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner()))
		{
			FGameplayTag ShootTag = FGameplayTag::RequestGameplayTag(FName("Ability.Action.Shoot"));
			
			ASC->TryActivateAbilitiesByTag(FGameplayTagContainer(ShootTag));
		}
	
	/*
	AActor* OwnerActor = GetOwner();

	if (!OwnerActor || !OwnerActor->HasAuthority() || !WeaponDefinition) return;
	
	FVector Origin;
	FVector Direction;
	
	if (IAimSource* AimInterface = Cast<IAimSource>(GetOwner()))
	{
		Origin = AimInterface->GetAimOrigin();
		Direction = AimInterface->GetAimDirection();
	}
	else
	{
		FRotator ViewRotation;
		OwnerActor->GetActorEyesViewPoint(Origin, ViewRotation);
		Direction = ViewRotation.Vector();
	}
	
	FVector EndLocation = Origin + (Direction * 5000.0f);
	
	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(OwnerActor);
	
	// Por tipo de objeto: la capsula del Pawn ignora el canal Visibility
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	
	bool bHit = GetWorld()->LineTraceSingleByObjectType(HitResult, Origin, EndLocation, ObjectParams, QueryParams);
	
	DrawDebugLine(GetWorld(), Origin, EndLocation, bHit ? FColor::Green : FColor::Red, false, 2.0f, 0, 1.5f);
	
	if (bHit)
	{
		DrawDebugBox(GetWorld(), HitResult.ImpactPoint, FVector(4.0f, 4.0f, 4.0f), FColor::Yellow, false, 2.0f, 0, 1.5f);
	}
	
	if (bHit && HitResult.GetActor())
	{
		AActor* TargetActor = HitResult.GetActor();
		
		UAbilitySystemComponent* SourceASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OwnerActor);
		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetActor);
		
		if (!SourceASC)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, TEXT("Error: SourceASC es Null"));
		}
		if (!TargetASC)
		{
			FString ObjetiveName = TargetActor ? TargetActor->GetName() : TEXT("Unknown");
			GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Purple, *FString::Printf(TEXT("Error: TargetASC es Null. Le disparaste a: %s"), *ObjetiveName));
		}
		if (WeaponDefinition && !WeaponDefinition->DamageEffect)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Orange, TEXT("Error: DamageEffect es Null"));
		}
		
		if (SourceASC && TargetASC && WeaponDefinition->DamageEffect)
		{
			FGameplayEffectContextHandle EffectContext = SourceASC->MakeEffectContext();
			EffectContext.AddSourceObject(this);
			
			EffectContext.AddHitResult(HitResult);
			
			FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(WeaponDefinition->DamageEffect, 1.0f, EffectContext);
			
			if (SpecHandle.IsValid())
			{
				SpecHandle.Data->SetSetByCallerMagnitude(FGameplayTag::RequestGameplayTag(FName("Data.Damage")), WeaponDefinition->BaseDamage);
				SourceASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
			}
		}
		
	}
	*/
}

UWeaponData* UOnMUEWC::GetWeaponData()
{
	return WeaponDefinition;
}

TSubclassOf<UGameplayEffect> UOnMUEWC::GetDamageEffectClass() const
{
	return WeaponDefinition ? WeaponDefinition->DamageEffect : nullptr;
}

// Called when the game starts
void UOnMUEWC::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}


// Called every frame
void UOnMUEWC::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

