#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryContext.h"
#include "BattleEQS.generated.h"

/** Amenaza enemiga conocida: usa el SNAPSHOT del controlador (no la referencia viva, que se limpia al perder Sight). */
UCLASS()
class PROYECTO_API UEnvQueryContext_BattleThreat : public UEnvQueryContext
{
	GENERATED_BODY()
public:
	virtual void ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const override;
};

#if WITH_EDITOR
class UEnvQuery;
namespace BattleEQSBuilder
{
	UEnvQuery* BuildQuery(UObject* Outer, FName Name, int32 Kind /*0 Flank 1 Cover 2 Retreat*/);
}
#endif
