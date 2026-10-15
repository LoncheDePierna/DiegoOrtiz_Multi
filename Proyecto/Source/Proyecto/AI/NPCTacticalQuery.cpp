#include "AI/NPCTacticalQuery.h"
#include "AI/EnvQueryContext_PerceivedPlayer.h"
#include "DataProviders/AIDataProvider_QueryParams.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryOption.h"
#include "EnvironmentQuery/Contexts/EnvQueryContext_Querier.h"
#include "EnvironmentQuery/Generators/EnvQueryGenerator_SimpleGrid.h"
#include "EnvironmentQuery/Tests/EnvQueryTest_Distance.h"
#include "EnvironmentQuery/Tests/EnvQueryTest_Pathfinding.h"

namespace
{
	void BindQueryFloat(UObject* Outer, FAIDataProviderFloatValue& Value, FName Name, float Default)
	{
		UAIDataProvider_QueryParams* Provider = NewObject<UAIDataProvider_QueryParams>(Outer);
		Provider->ParamName = Name;
		Value.DataBinding = Provider;
		Value.DataField = GET_MEMBER_NAME_CHECKED(UAIDataProvider_QueryParams, FloatValue);
		Value.DefaultValue = Default;
	}
}

UEnvQuery* CreateNPCTacticalQuery(UObject* Outer)
{
	UEnvQuery* Query = NewObject<UEnvQuery>(Outer, NAME_None, RF_Transient);
	UEnvQueryOption* Option = NewObject<UEnvQueryOption>(Query);
	UEnvQueryGenerator_SimpleGrid* Grid = NewObject<UEnvQueryGenerator_SimpleGrid>(Option);
	Grid->GenerateAround = UEnvQueryContext_PerceivedPlayer::StaticClass();
	BindQueryFloat(Grid, Grid->GridSize, TEXT("TacticalRadius"), 1000.f);
	// Radio / 4 da como máximo una cuadrícula de 9 x 9 antes del filtrado circular.
	BindQueryFloat(Grid, Grid->SpaceBetween, TEXT("TacticalSpacing"), 250.f);
	Grid->ProjectionData.TraceMode = EEnvQueryTrace::Navigation;
	Grid->ProjectionData.ProjectUp = 300.f;
	Grid->ProjectionData.ProjectDown = 500.f;
	Option->Generator = Grid;

	UEnvQueryTest_Distance* Distance = NewObject<UEnvQueryTest_Distance>(Option);
	Distance->TestOrder = 0;
	Distance->TestMode = EEnvTestDistance::Distance2D;
	Distance->DistanceTo = UEnvQueryContext_PerceivedPlayer::StaticClass();
	Distance->TestPurpose = EEnvTestPurpose::FilterAndScore;
	Distance->FilterType = EEnvTestFilterType::Range;
	Distance->FloatValueMin.DefaultValue = 0.f;
	BindQueryFloat(Distance, Distance->FloatValueMax, TEXT("TacticalRadius"), 1000.f);
	Distance->ScoringEquation = EEnvTestScoreEquation::Linear;
	Distance->ScoringFactor.DefaultValue = 1.f;
	Option->Tests.Add(Distance);

	UEnvQueryTest_Pathfinding* Path = NewObject<UEnvQueryTest_Pathfinding>(Option);
	Path->TestOrder = 1;
	Path->TestMode = EEnvTestPathfinding::PathExist;
	Path->Context = UEnvQueryContext_Querier::StaticClass();
	Path->PathFromContext.DefaultValue = true;
	Path->TestPurpose = EEnvTestPurpose::Filter;
	Path->FilterType = EEnvTestFilterType::Match;
	Path->BoolValue.DefaultValue = true;
	Option->Tests.Add(Path);
	Query->GetOptionsMutable().Add(Option);
	return Query;
}
