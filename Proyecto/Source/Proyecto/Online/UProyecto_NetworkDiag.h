// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UProyecto_NetworkDiag.generated.h"

UCLASS()
class PROYECTO_API AUProyecto_NetworkDiag : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AUProyecto_NetworkDiag();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

};
