#include "BattleSimulator/BattleEQS.h"
#include "BattleSimulator/BattleAIController.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Point.h"
#include "GameFramework/Pawn.h"

#if WITH_EDITOR
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryOption.h"
#include "EnvironmentQuery/Contexts/EnvQueryContext_Querier.h"
#include "EnvironmentQuery/Contexts/EnvQueryContext_Item.h"
#include "EnvironmentQuery/Generators/EnvQueryGenerator_SimpleGrid.h"
#include "EnvironmentQuery/Generators/EnvQueryGenerator_Donut.h"
#include "EnvironmentQuery/Tests/EnvQueryTest_Distance.h"
#include "EnvironmentQuery/Tests/EnvQueryTest_Dot.h"
#include "EnvironmentQuery/Tests/EnvQueryTest_Pathfinding.h"
#include "EnvironmentQuery/Tests/EnvQueryTest_Trace.h"
#endif

void UEnvQueryContext_BattleThreat::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	const APawn* Querier = Cast<APawn>(QueryInstance.Owner.Get());
	const ABattleAIController* C = Querier ? Cast<ABattleAIController>(Querier->GetController()) : nullptr;
	if (C && C->HasThreatSnapshot())
	{
		UEnvQueryItemType_Point::SetContextHelper(ContextData, C->ThreatSnapshotLocation);
	}
	// Sin snapshot no hay contexto: no se sustituye por el origen del mundo ni por el querier.
}

#if WITH_EDITOR
namespace BattleEQSBuilder
{
	template <typename T>
	T* Test(UEnvQueryOption* Option, int32 Order)
	{
		T* Tst = NewObject<T>(Option);
		Tst->TestOrder = Order;
		Option->Tests.Add(Tst);
		return Tst;
	}

	UEnvQuery* BuildQuery(UObject* Outer, FName Name, int32 Kind)
	{
		UEnvQuery* Query = NewObject<UEnvQuery>(Outer, Name, RF_Public | RF_Standalone);
		UEnvQueryOption* Option = NewObject<UEnvQueryOption>(Query);
		UEnvQueryGenerator_SimpleGrid* Grid = NewObject<UEnvQueryGenerator_SimpleGrid>(Option);
		Grid->GenerateAround = UEnvQueryContext_Querier::StaticClass();
		Grid->GridSize.DefaultValue = Kind == 0 ? 1400.f : (Kind == 1 ? 1600.f : 1800.f); // lado total (radio 700/800/900)
		Grid->SpaceBetween.DefaultValue = 200.f;
		Grid->ProjectionData.TraceMode = EEnvQueryTrace::Navigation;
		Grid->ProjectionData.ProjectUp = 300.f;
		Grid->ProjectionData.ProjectDown = 500.f;
		Option->Generator = Grid;

		// Ruta existente hacia el punto (todas las consultas).
		UEnvQueryTest_Pathfinding* Path = Test<UEnvQueryTest_Pathfinding>(Option, 0);
		Path->TestMode = EEnvTestPathfinding::PathExist;
		Path->Context = UEnvQueryContext_Querier::StaticClass();
		Path->PathFromContext.DefaultValue = true;
		Path->TestPurpose = EEnvTestPurpose::Filter;
		Path->FilterType = EEnvTestFilterType::Match;
		Path->BoolValue.DefaultValue = true;

		if (Kind == 1) // COVER: ocultacion respecto de la amenaza
		{
			UEnvQueryTest_Trace* Trace = Test<UEnvQueryTest_Trace>(Option, 1);
			Trace->TraceData.SetGeometryOnly();
			Trace->TraceData.TraceShape = EEnvTraceShape::Line;
			Trace->TraceData.TraceChannel = UEngineTypes::ConvertToTraceType(ECC_Visibility);
			Trace->Context = UEnvQueryContext_BattleThreat::StaticClass();
			Trace->TraceFromContext.DefaultValue = false; // desde el item hacia la amenaza
			Trace->ItemHeightOffset.DefaultValue = 80.f;
			Trace->ContextHeightOffset.DefaultValue = 80.f;
			Trace->TestPurpose = EEnvTestPurpose::Filter;
			Trace->FilterType = EEnvTestFilterType::Match;
			Trace->BoolValue.DefaultValue = true; // true = hay geometria interpuesta (oculto). Verificado en runtime.

			UEnvQueryTest_Distance* NotTooClose = Test<UEnvQueryTest_Distance>(Option, 2);
			NotTooClose->TestMode = EEnvTestDistance::Distance2D;
			NotTooClose->DistanceTo = UEnvQueryContext_BattleThreat::StaticClass();
			NotTooClose->TestPurpose = EEnvTestPurpose::Filter;
			NotTooClose->FilterType = EEnvTestFilterType::Minimum;
			NotTooClose->FloatValueMin.DefaultValue = 300.f;

			UEnvQueryTest_Distance* Near = Test<UEnvQueryTest_Distance>(Option, 3);
			Near->TestMode = EEnvTestDistance::Distance2D;
			Near->DistanceTo = UEnvQueryContext_Querier::StaticClass();
			Near->TestPurpose = EEnvTestPurpose::Score;
			Near->ScoringEquation = EEnvTestScoreEquation::Linear;
			Near->ScoringFactor.DefaultValue = -1.f; // favorece puntos cercanos a la unidad
		}
		else if (Kind == 0) // FLANK: lateral respecto del eje amenaza-unidad
		{
			UEnvQueryTest_Dot* Dot = Test<UEnvQueryTest_Dot>(Option, 1);
			// Propiedades protegidas: se escriben por reflexion.
			FEnvDirection* A = Dot->GetClass()->FindPropertyByName(TEXT("LineA"))->ContainerPtrToValuePtr<FEnvDirection>(Dot);
			FEnvDirection* B = Dot->GetClass()->FindPropertyByName(TEXT("LineB"))->ContainerPtrToValuePtr<FEnvDirection>(Dot);
			A->DirMode = EEnvDirection::TwoPoints;
			A->LineFrom = UEnvQueryContext_BattleThreat::StaticClass();
			A->LineTo = UEnvQueryContext_Querier::StaticClass();
			B->DirMode = EEnvDirection::TwoPoints;
			B->LineFrom = UEnvQueryContext_BattleThreat::StaticClass();
			B->LineTo = UEnvQueryContext_Item::StaticClass();
			*Dot->GetClass()->FindPropertyByName(TEXT("TestMode"))->ContainerPtrToValuePtr<EEnvTestDot>(Dot) = EEnvTestDot::Dot2D;
			*Dot->GetClass()->FindPropertyByName(TEXT("bAbsoluteValue"))->ContainerPtrToValuePtr<bool>(Dot) = true;
			Dot->TestPurpose = EEnvTestPurpose::Score;
			Dot->ScoringEquation = EEnvTestScoreEquation::Linear;
			Dot->ScoringFactor.DefaultValue = -1.f; // |dot| bajo = perpendicular = lateral

			UEnvQueryTest_Distance* Ring = Test<UEnvQueryTest_Distance>(Option, 2);
			Ring->TestMode = EEnvTestDistance::Distance2D;
			Ring->DistanceTo = UEnvQueryContext_BattleThreat::StaticClass();
			Ring->TestPurpose = EEnvTestPurpose::Filter;
			Ring->FilterType = EEnvTestFilterType::Range;
			Ring->FloatValueMin.DefaultValue = 350.f;
			Ring->FloatValueMax.DefaultValue = 1000.f;
		}
		else // RETREAT: separacion creciente de la amenaza (no exige oclusion)
		{
			UEnvQueryTest_Distance* Far = Test<UEnvQueryTest_Distance>(Option, 1);
			Far->TestMode = EEnvTestDistance::Distance2D;
			Far->DistanceTo = UEnvQueryContext_BattleThreat::StaticClass();
			Far->TestPurpose = EEnvTestPurpose::FilterAndScore;
			Far->FilterType = EEnvTestFilterType::Minimum;
			Far->FloatValueMin.DefaultValue = 500.f;
			Far->ScoringEquation = EEnvTestScoreEquation::Linear;
			Far->ScoringFactor.DefaultValue = 1.f;
		}
		Query->GetOptionsMutable().Add(Option);
		return Query;
	}
}
#endif
