#include "BattleSimulator/BattleAIController.h"
#include "BattleSimulator/BattleUnit.h"
#include "BattleSimulator/BattleManager.h"
#include "Components/StateTreeAIComponent.h"
#include "StateTree.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "Engine/World.h"

// Configura el StateTree y la vista (AIPerception).
ABattleAIController::ABattleAIController()
{
	PrimaryActorTick.bCanEverTick = false;
	bWantsPlayerState = false;

	StateTreeComp = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeAI"));
	StateTreeComp->SetStartLogicAutomatically(false);

	UAIPerceptionComponent* Perc = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));
	SetPerceptionComponent(*Perc);

	UAISenseConfig_Sight* Sight = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	Sight->SightRadius = 1500.f;
	Sight->LoseSightRadius = 2000.f;
	Sight->PeripheralVisionAngleDegrees = 60.f;
	Sight->DetectionByAffiliation.bDetectEnemies = true;
	Sight->DetectionByAffiliation.bDetectFriendlies = false;
	Sight->DetectionByAffiliation.bDetectNeutrals = false;
	Sight->AutoSuccessRangeFromLastSeenLocation = -1.f; // sin "visión automatica" a traves de obstaculos
	Sight->SetMaxAge(0.f);
	Perc->ConfigureSense(*Sight);
	Perc->SetDominantSense(Sight->GetSenseImplementation());
}

ABattleUnit* ABattleAIController::GetUnit() const { return Cast<ABattleUnit>(GetPawn()); }

FGenericTeamId ABattleAIController::GetGenericTeamId() const
{
	const ABattleUnit* U = GetUnit();
	return U ? U->GetGenericTeamId() : FGenericTeamId::NoTeam;
}

ETeamAttitude::Type ABattleAIController::GetTeamAttitudeTowards(const AActor& Other) const
{
	const ABattleUnit* Me = GetUnit();
	const ABattleUnit* O = Cast<ABattleUnit>(&Other);
	if (!Me || !O) return ETeamAttitude::Neutral;
	return Me->Team == O->Team ? ETeamAttitude::Friendly : ETeamAttitude::Hostile;
}

// Conecta la percepcion y arranca el StateTree del arquetipo.
void ABattleAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	ABattleUnit* U = Cast<ABattleUnit>(InPawn);
	if (!U) return;

	if (PerceptionComponent)
	{
		PerceptionComponent->OnTargetPerceptionUpdated.RemoveDynamic(this, &ABattleAIController::OnTargetPerceptionUpdated);
		PerceptionComponent->OnTargetPerceptionUpdated.AddDynamic(this, &ABattleAIController::OnTargetPerceptionUpdated);
		PerceptionComponent->RequestStimuliListenerUpdate();
	}

	// Equipo y arquetipo ya estan asignados (spawn diferido) antes de arrancar la logica.
	UStateTree* Tree = nullptr;
	if (ABattleManager* M = ABattleManager::Get(GetWorld())) Tree = M->GetStateTree(U->Archetype);
	if (Tree)
	{
		StateTreeComp->SetStateTree(Tree);
		StateTreeComp->StartLogic();
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("BattleAI: no hay StateTree para %s (¿falta ejecutar Battle.BuildAssets?)"), BattleNames::ArchetypeName(U->Archetype));
	}
}

void ABattleAIController::OnUnPossess()
{
	if (StateTreeComp) StateTreeComp->StopLogic(TEXT("Unpossess"));
	Super::OnUnPossess();
}

void ABattleAIController::PruneInvalid()
{
	PerceivedEnemies.RemoveAll([](const TWeakObjectPtr<ABattleUnit>& P) { return !P.IsValid() || !P->IsAlive(); });
	if (Target.IsValid() && !Target->IsAlive()) { SetTarget(nullptr); }
}

// Actualiza la lista de enemigos vistos y recuerda donde se perdio al objetivo.
void ABattleAIController::OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	ABattleUnit* Enemy = Cast<ABattleUnit>(Actor);
	const ABattleUnit* Me = GetUnit();
	if (!Enemy || !Me || !Me->IsEnemyOf(Enemy)) return;

	if (Stimulus.WasSuccessfullySensed() && Enemy->IsAlive())
	{
		PerceivedEnemies.AddUnique(Enemy);
	}
	else
	{
		PerceivedEnemies.Remove(Enemy);
		if (Target.Get() == Enemy)
		{
			// Memoria acotada: ultima posicion conocida durante SearchMemoryTime.
			LastKnownLocation = Stimulus.StimulusLocation;
			bHasLastKnown = true;
			LastKnownTime = GetWorld()->GetTimeSeconds();
		}
	}
	ReevaluateTarget();
}

void ABattleAIController::SetTarget(ABattleUnit* NewTarget)
{
	if (Target.Get() == NewTarget) return;
	Target = NewTarget;
	++TargetRevision;
	if (NewTarget)
	{
		bHasLastKnown = false;
		CaptureThreatSnapshot();
	}
	if (ABattleUnit* U = GetUnit()) U->DebugTarget = NewTarget;
}

// Guarda una foto de la posicion de la amenaza para las consultas EQS.
void ABattleAIController::CaptureThreatSnapshot()
{
	if (ABattleUnit* T = Target.Get())
	{
		ThreatSnapshotLocation = T->GetActorLocation();
		ThreatSnapshotRotation = T->GetActorRotation();
		bThreatSnapshot = true;
	}
	else if (bHasLastKnown)
	{
		ThreatSnapshotLocation = LastKnownLocation;
		bThreatSnapshot = true;
	}
}

// Elige el enemigo visto mas cercano; solo cambia si el nuevo es claramente mejor.
void ABattleAIController::ReevaluateTarget()
{
	ABattleUnit* Me = GetUnit();
	if (!Me || !Me->IsAlive()) return;
	PruneInvalid();

	ABattleUnit* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<ABattleUnit>& P : PerceivedEnemies)
	{
		const float D = FVector::Dist2D(Me->GetActorLocation(), P->GetActorLocation());
		if (D < BestDist) { BestDist = D; Best = P.Get(); }
	}

	ABattleUnit* Current = Target.Get();
	if (!Best)
	{
		if (Current)
		{
			// Sin enemigos percibidos: el actual se perdio. Mantener memoria de ultima posicion.
			if (!bHasLastKnown)
			{
				LastKnownLocation = Current->GetActorLocation();
				bHasLastKnown = true;
				LastKnownTime = GetWorld()->GetTimeSeconds();
			}
			SetTarget(nullptr);
		}
		return;
	}
	if (!Current || !PerceivedEnemies.Contains(Current))
	{
		SetTarget(Best);
		return;
	}
	const float CurDist = FVector::Dist2D(Me->GetActorLocation(), Current->GetActorLocation());
	if (Best != Current && BestDist < CurDist * (1.f - RetargetImprovement))
	{
		SetTarget(Best);
	}
	else
	{
		CaptureThreatSnapshot();
	}
}

bool ABattleAIController::HasTarget() const
{
	return Target.IsValid() && Target->IsAlive();
}

bool ABattleAIController::HasLastKnown() const
{
	return bHasLastKnown && GetWorld() && (GetWorld()->GetTimeSeconds() - LastKnownTime) < SearchMemoryTime;
}

void ABattleAIController::NotifyDamaged(ABattleUnit* Source)
{
	// Un daño solo registra la posicion de la amenaza; nunca habilita disparar a traves de paredes.
	if (!Source || !HasTarget())
	{
		if (Source && Source->IsAlive() && !HasTarget())
		{
			LastKnownLocation = Source->GetActorLocation();
			bHasLastKnown = true;
			LastKnownTime = GetWorld()->GetTimeSeconds();
		}
	}
}

void ABattleAIController::HandleOwnerDied()
{
	PerceivedEnemies.Reset();
	Target.Reset();
	bHasLastKnown = false;
	bThreatSnapshot = false;
	++TargetRevision;
	StopMovement();
	if (PerceptionComponent) PerceptionComponent->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
	// El StateTree sigue activo para pasar a su estado Dead (visible en el Debugger) hasta destruir la unidad.
}
