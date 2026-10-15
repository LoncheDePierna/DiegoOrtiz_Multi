#include "AI/CustomAIController.h"
#include "Components/StateTreeAIComponent.h"
#include "NativeGameplayTags.h"
#include "AI/NPCTacticalQuery.h"
#include "AISystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AIPerceptionSystem.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_NPC_RequestCover, "NPC.RequestCover");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_NPC_SightAcquired, "NPC.Sight.Acquired");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_NPC_SightLost, "NPC.Sight.Lost");

ACustomAIController::ACustomAIController()
{
    StateTreeComponent = CreateDefaultSubobject<UStateTreeAIComponent>(
        TEXT("StateTreeComponent"));

    StateTreeComponent->SetStartLogicAutomatically(false);
    BrainComponent = StateTreeComponent;

    bStartAILogicOnPossess = false;
    bStopAILogicOnUnposses = true;

    SightPerception = CreateDefaultSubobject<UAIPerceptionComponent>(
        TEXT("SightPerception"));

    SetPerceptionComponent(*SightPerception);

    SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(
        TEXT("SightConfig"));

    SightConfig->SightRadius = 1800.f;
    SightConfig->LoseSightRadius = 2200.f;
    SightConfig->PeripheralVisionAngleDegrees = 60.f;
    SightConfig->AutoSuccessRangeFromLastSeenLocation = FAISystem::InvalidRange;
    SightConfig->DetectionByAffiliation.bDetectEnemies = true;
    SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
    SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
    SightConfig->SetMaxAge(5.f);

    SightPerception->ConfigureSense(*SightConfig);
    SightPerception->SetDominantSense(UAISense_Sight::StaticClass());
}

void ACustomAIController::BeginPlay()
{
    Super::BeginPlay();

    ActorSpawnedHandle = GetWorld()->AddOnActorSpawnedHandler(
        FOnActorSpawned::FDelegate::CreateUObject(
            this,
            &ACustomAIController::RegisterSightSource));

    InitializeSight();
    StartStateTree();
}

void ACustomAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

    if (HasActorBegunPlay())
    {
        InitializeSight();
        StartStateTree();
    }
}

void ACustomAIController::OnUnPossess()
{
    if (IsValid(StateTreeComponent))
    {
        StateTreeComponent->StopLogic(TEXT("Pawn liberado"));
    }

    StopMovement();
    SetVisiblePlayer(nullptr);

    Super::OnUnPossess();
}

void ACustomAIController::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
    }

    if (IsValid(SightPerception))
    {
        SightPerception->OnTargetPerceptionUpdated.RemoveDynamic(
            this,
            &ACustomAIController::OnSightUpdated);
    }

    if (IsValid(StateTreeComponent))
    {
        StateTreeComponent->StopLogic(TEXT("Fin de juego"));
    }

    SetVisiblePlayer(nullptr);

    Super::EndPlay(EndPlayReason);
}

void ACustomAIController::StartStateTree()
{
    if (!GetPawn() || !IsValid(StateTreeComponent))
    {
        return;
    }

    if (!StateTreeComponent->IsRunning())
    {
        StateTreeComponent->StartLogic();

        // Reenviar la detección si ocurrió antes del arranque del árbol.
        if (StateTreeComponent->IsRunning() && HasLineOfSight)
        {
            StateTreeComponent->SendStateTreeEvent(
                TAG_NPC_SightAcquired);
        }
    }
}

void ACustomAIController::RegisterSightSource(AActor* Actor)
{
    APawn* DetectedPawn = Cast<APawn>(Actor);

    if (!IsValid(DetectedPawn) || DetectedPawn == GetPawn())
    {
        return;
    }

    if (UAIPerceptionSystem* System =
        UAIPerceptionSystem::GetCurrent(GetWorld()))
    {
        System->RegisterSourceForSenseClass(
            UAISense_Sight::StaticClass(),
            *DetectedPawn);
    }
}

void ACustomAIController::InitializeSight()
{
    if (!IsValid(SightPerception))
    {
        SightPerception = GetPerceptionComponent();
    }

    if (!ensureMsgf(
        IsValid(SightPerception),
        TEXT("El controlador %s no tiene un componente de percepción válido."),
        *GetName()))
    {
        return;
    }

    // Recuperar la configuración del componente para conservar
    // los valores editados en el Blueprint.
    UAISenseConfig_Sight* ExistingConfig =
        Cast<UAISenseConfig_Sight>(
            SightPerception->GetSenseConfig(
                UAISense::GetSenseID<UAISense_Sight>()));

    if (IsValid(ExistingConfig))
    {
        SightConfig = ExistingConfig;
    }

    // Si no queda ninguna configuración válida, crear una de respaldo.
    if (!IsValid(SightConfig))
    {
        SightConfig = NewObject<UAISenseConfig_Sight>(this);

        SightConfig->SightRadius = 1800.f;
        SightConfig->LoseSightRadius = 2200.f;
        SightConfig->PeripheralVisionAngleDegrees = 60.f;
        SightConfig->SetMaxAge(5.f);
    }

    SightConfig->LoseSightRadius = FMath::Max(
        SightConfig->SightRadius,
        SightConfig->LoseSightRadius);

    SightConfig->AutoSuccessRangeFromLastSeenLocation =
        FAISystem::InvalidRange;

    SightConfig->DetectionByAffiliation.bDetectEnemies = true;
    SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
    SightConfig->DetectionByAffiliation.bDetectNeutrals = true;

    SightPerception->OnTargetPerceptionUpdated.AddUniqueDynamic(
        this,
        &ACustomAIController::OnSightUpdated);

    SightPerception->ConfigureSense(*SightConfig);
    SightPerception->SetDominantSense(UAISense_Sight::StaticClass());

    for (TActorIterator<APawn> It(GetWorld()); It; ++It)
    {
        RegisterSightSource(*It);
    }

    SightPerception->RequestStimuliListenerUpdate();

    // Lectura inicial única. Los cambios posteriores llegan por eventos.
    TArray<AActor*> VisibleActors;

    SightPerception->GetCurrentlyPerceivedActors(
        UAISense_Sight::StaticClass(),
        VisibleActors);

    for (AActor* Actor : VisibleActors)
    {
        APawn* DetectedPawn = Cast<APawn>(Actor);

        if (IsValid(DetectedPawn) && DetectedPawn->IsPlayerControlled())
        {
            SetVisiblePlayer(DetectedPawn);
            return;
        }
    }

    SetVisiblePlayer(nullptr);
}

void ACustomAIController::OnSightUpdated(
    AActor* Actor,
    FAIStimulus Stimulus)
{
    if (!GetPawn() ||
        Stimulus.Type != UAISense::GetSenseID<UAISense_Sight>())
    {
        return;
    }

    APawn* Player = Cast<APawn>(Actor);

    if (!IsValid(Player) ||
        (!Player->IsPlayerControlled() && Player != PerceivedPlayer))
    {
        return;
    }

    if (Stimulus.WasSuccessfullySensed())
    {
        if (!HasLineOfSight || PerceivedPlayer == Player)
        {
            SetVisiblePlayer(Player);
        }
    }
    else if (PerceivedPlayer == Player)
    {
        // La pérdida de visión no espera al olvido por MaxAge.
        SetVisiblePlayer(nullptr);
    }
}

void ACustomAIController::SetVisiblePlayer(APawn* Player)
{
    const bool bVisible = IsValid(Player);

    if (HasLineOfSight == bVisible && PerceivedPlayer == Player)
    {
        return;
    }

    if (IsValid(PerceivedPlayer))
    {
        PerceivedPlayer->OnDestroyed.RemoveDynamic(
            this,
            &ACustomAIController::OnPlayerDestroyed);
    }

    PerceivedPlayer = Player;
    HasLineOfSight = bVisible;
    ++SightRevision;

    if (bVisible)
    {
        Player->OnDestroyed.AddUniqueDynamic(
            this,
            &ACustomAIController::OnPlayerDestroyed);
    }

    if (IsValid(StateTreeComponent) && StateTreeComponent->IsRunning())
    {
        StateTreeComponent->SendStateTreeEvent(
            bVisible ? TAG_NPC_SightAcquired : TAG_NPC_SightLost);
    }
}

void ACustomAIController::OnPlayerDestroyed(AActor* Actor)
{
    if (Actor == PerceivedPlayer)
    {
        SetVisiblePlayer(nullptr);
    }
}

UEnvQuery* ACustomAIController::GetTacticalQuery()
{
    if (!TacticalQuery)
    {
        TacticalQuery = CreateNPCTacticalQuery(this);
    }

    return TacticalQuery;
}

void ACustomAIController::RequestCover()
{
    if (GetPawn() &&
        IsValid(StateTreeComponent) &&
        StateTreeComponent->IsRunning())
    {
        StateTreeComponent->SendStateTreeEvent(
            TAG_NPC_RequestCover);
    }
}