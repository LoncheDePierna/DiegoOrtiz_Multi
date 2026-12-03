// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "AbilitySystemComponent.h"

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OnMUEWC.generated.h"

class UWeaponData;

UCLASS( ClassGroup=(Combat), meta=(BlueprintSpawnableComponent) )
class PROYECTO_API UOnMUEWC : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UOnMUEWC();

	void TryStartFire();
	
	UWeaponData* GetWeaponData();
	
	TSubclassOf<UGameplayEffect> GetDamageEffectClass() const;
	
protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	UWeaponData* WeaponDefinition;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

		
};
