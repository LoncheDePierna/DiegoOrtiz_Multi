// Fill out your copyright notice in the Description page of Project Settings.


#include "Actors/APickUp.h"

// Sets default values
AAPickUp::AAPickUp()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	bReplicates = true;
}

void AAPickUp::PickUp()
{
	if (!HasAuthority() || !bIsAvailable)
		return;

	bIsAvailable = false;

	// OnRep se ejecuta en los clientes; actualizamos el servidor aquí.
	UpdatePickupVisuals(bIsAvailable);
	ForceNetUpdate();
}

// Called when the game starts or when spawned
void AAPickUp::BeginPlay()
{
	Super::BeginPlay();
	UpdatePickupVisuals(bIsAvailable);
	
	if (HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("Servidor: Se creo el cartucho %s en el mundo"), *GetName());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Cliente: Recibio la replicacion del cartucho %s en el mundo"), *GetName());
	}
	
}

// Called every frame
void AAPickUp::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

void AAPickUp::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(AAPickUp, bIsAvailable);
	
}

void AAPickUp::OnRep_IsAvailable()
{
	UpdatePickupVisuals(bIsAvailable);
}

