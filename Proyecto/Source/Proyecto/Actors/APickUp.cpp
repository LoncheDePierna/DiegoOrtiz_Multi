#include "Actors/APickUp.h"

#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "ProyectoCharacter.h"

// Sets default values
AAPickUp::AAPickUp()
{
    // No necesitamos Tick.
    PrimaryActorTick.bCanEverTick = false;

    // Component Instance
    BoxCollision = CreateDefaultSubobject<UBoxComponent>(
        TEXT("CollisionBox"));

    // Give it a size
    BoxCollision->SetBoxExtent(FVector(50.0f));

    // Set collision preset
    BoxCollision->SetCollisionProfileName(
        TEXT("OverlapAllDynamic"));
    BoxCollision->SetGenerateOverlapEvents(true);

    // Attach it as the root
    SetRootComponent(BoxCollision);

    // Tells if this Actor will be replicated
    bReplicates = true;
}

// Called when the game starts or when spawned
void AAPickUp::BeginPlay()
{
    Super::BeginPlay();

    UpdatePickupVisuals();

    if (HasAuthority())
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("Servidor: Se creo el cartucho %s en el mundo"),
            *GetName());
    }
    else
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("Cliente: Recibida la replicacion del cartucho %s"),
            *GetName());
    }
}

void AAPickUp::GetLifetimeReplicatedProps(
    TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AAPickUp, bIsAvailable);
    DOREPLIFETIME(AAPickUp, CurrentAmmo);
}

void AAPickUp::NotifyActorBeginOverlap(AActor* OtherActor)
{
    Super::NotifyActorBeginOverlap(OtherActor);

    PickUp(OtherActor);
}

void AAPickUp::PickUp(AActor* OtherActor)
{
    // Usamos authority y evitamos consumirlo varias veces.
    if (!HasAuthority() || !bIsAvailable)
    {
        return;
    }

    AProyectoCharacter* Character =
        Cast<AProyectoCharacter>(OtherActor);

    if (!Character)
    {
        return;
    }

    bIsAvailable = false;

    // Old Value from my replicated property
    const int32 OldAmmo = CurrentAmmo;
    CurrentAmmo = 10;

    // Aquí debes sumar munición al personaje
    // usando la función de tu sistema de armas.

    // Actualizamos también el servidor.
    OnRep_IsAvailable();
    OnRep_SetAmmoParticles(OldAmmo);

    ForceNetUpdate();

    // El servidor destruye el actor después de 5 segundos.
    SetLifeSpan(5.0f);
}

void AAPickUp::OnRep_IsAvailable()
{
    UpdatePickupVisuals();
}

void AAPickUp::UpdatePickupVisuals()
{
    SetActorHiddenInGame(!bIsAvailable);
    SetActorEnableCollision(bIsAvailable);
}

void AAPickUp::OnRep_SetAmmoParticles(int32 OldAmmo)
{
    const FString RoleName =
        HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT");

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("%s Actor: OLD AMMO: %d | CURRENT AMMO: %d"),
        *RoleName,
        OldAmmo,
        CurrentAmmo);
}