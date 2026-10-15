#include "AI/EnvQueryContext_PerceivedPlayer.h"
#include "AI/CustomAIController.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"
#include "GameFramework/Pawn.h"

void UEnvQueryContext_PerceivedPlayer::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	const APawn* Querier = Cast<APawn>(QueryInstance.Owner.Get());
	const ACustomAIController* Controller = Querier ? Cast<ACustomAIController>(Querier->GetController()) : nullptr;
	if (Controller && Controller->HasLineOfSight && IsValid(Controller->PerceivedPlayer))
	{
		UEnvQueryItemType_Actor::SetContextHelper(ContextData, Controller->PerceivedPlayer);
	}
	// Sin objetivo no hay contexto: no sustituirlo por el NPC ni por el origen del mundo.
}
