#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "APickUp.generated.h"

class UBoxComponent;

UCLASS()
class PROYECTO_API AAPickUp : public AActor
{
    GENERATED_BODY()

public:
    // Sets default values for this actor's properties
    AAPickUp();

    // Set a collision component
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UBoxComponent* BoxCollision;

    UPROPERTY(ReplicatedUsing = OnRep_IsAvailable,
        BlueprintReadOnly, Category = "Replicated")
    bool bIsAvailable = true;

    UPROPERTY(ReplicatedUsing = OnRep_SetAmmoParticles,
        BlueprintReadOnly, Category = "Replicated")
    int32 CurrentAmmo = 0;

    // Permite que el Blueprint siga llamando a PickUp.
    // OtherActor debe ser el personaje que recoge el pickup.
    UFUNCTION(BlueprintCallable, Category = "Pickup")
    void PickUp(AActor* OtherActor);

    UFUNCTION()
    void OnRep_IsAvailable();

    UFUNCTION()
    void OnRep_SetAmmoParticles(int32 OldAmmo);

    virtual void GetLifetimeReplicatedProps(
        TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

protected:
    // Called when the game starts or when spawned
    virtual void BeginPlay() override;

private:
    void UpdatePickupVisuals();
};