// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "APickUp.generated.h"

UCLASS()
class PROYECTO_API AAPickUp : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AAPickUp();

	UPROPERTY(ReplicatedUsing = OnRep_IsAvailable, EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	bool bIsAvailable = true;
	
	UFUNCTION(BlueprintCallable, Category = "PickUp")
	void PickUp();
	
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Pickup")
	void UpdatePickupVisuals(bool IsAvailable);
	
public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
private:
	UFUNCTION()
	void OnRep_IsAvailable();
	
	
};
