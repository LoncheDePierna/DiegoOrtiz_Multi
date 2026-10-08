#include "AI/CustomAIController.h"
#include "Components/StateTreeAIComponent.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_NPC_RequestCover, "NPC.RequestCover");

ACustomAIController::ACustomAIController()
{
	StateTreeComponent = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeComponent"));
	StateTreeComponent->SetStartLogicAutomatically(false);
	BrainComponent = StateTreeComponent;
	bStartAILogicOnPossess = false;
	bStopAILogicOnUnposses = true;
}

void ACustomAIController::BeginPlay()
{
	Super::BeginPlay();

	if (GetPawn() && !StateTreeComponent->IsRunning())
	{
		StateTreeComponent->StartLogic();
	}
}

void ACustomAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (HasActorBegunPlay() && GetPawn() && !StateTreeComponent->IsRunning())
	{
		StateTreeComponent->StartLogic();
	}
}

void ACustomAIController::OnUnPossess()
{
	StateTreeComponent->StopLogic(TEXT("Pawn liberado"));
	StopMovement();
	Super::OnUnPossess();
}

void ACustomAIController::RequestCover()
{
	if (GetPawn() && StateTreeComponent->IsRunning())
	{
		StateTreeComponent->SendStateTreeEvent(TAG_NPC_RequestCover);
	}
}
