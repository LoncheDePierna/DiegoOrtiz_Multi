// Pruebas automatizadas del muestreador Markov. Ejecutar: -ExecCmds="Automation RunTests Battle; Quit"
#include "Misc/AutomationTest.h"
#include "BattleSimulator/BattleMarkov.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleMarkovRowsTest, "Battle.Markov.DefaultRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FBattleMarkovRowsTest::RunTest(const FString&)
{
	int32 Rows = 0;
	float Prev[3][3] = {};
	for (int32 A = 0; A < 3; ++A)
	{
		for (int32 R = 0; R < 3; ++R)
		{
			float W[3];
			FBattleMarkov::GetDefaultRow((EBattleArchetype)A, R, W);
			FString Err;
			TestTrue(TEXT("fila valida"), FBattleMarkov::ValidateRow(W, Err));
			TestTrue(TEXT("suma 1"), FMath::IsNearlyEqual(W[0] + W[1] + W[2], 1.f, 1e-4f));
			++Rows;
		}
	}
	TestEqual(TEXT("nueve filas base"), Rows, 9);
	// Las filas deben diferir entre si (no es un aleatorio uniforme sin memoria).
	float A0[3], A1[3];
	FBattleMarkov::GetDefaultRow(EBattleArchetype::Melee, 0, A0);
	FBattleMarkov::GetDefaultRow(EBattleArchetype::Melee, 2, A1);
	TestTrue(TEXT("filas distintas"), !FMath::IsNearlyEqual(A0[0], A1[0]));
	(void)Prev;
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleMarkovSampleTest, "Battle.Markov.Sampler",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FBattleMarkovSampleTest::RunTest(const FString&)
{
	const float Row[3] = { 0.6f, 0.3f, 0.1f };
	const bool All[3] = { true, true, true };

	// Umbrales acumulados: inicio, entre umbrales y cerca de 1.
	TestEqual(TEXT("roll 0.0 -> 0"), FBattleMarkov::Sample(Row, All, INDEX_NONE, 0.8f, 0.0f).Index, 0);
	TestEqual(TEXT("roll 0.59 -> 0"), FBattleMarkov::Sample(Row, All, INDEX_NONE, 0.8f, 0.59f).Index, 0);
	TestEqual(TEXT("roll 0.61 -> 1"), FBattleMarkov::Sample(Row, All, INDEX_NONE, 0.8f, 0.61f).Index, 1);
	TestEqual(TEXT("roll 0.91 -> 2"), FBattleMarkov::Sample(Row, All, INDEX_NONE, 0.8f, 0.91f).Index, 2);
	TestEqual(TEXT("roll 0.9999 -> 2"), FBattleMarkov::Sample(Row, All, INDEX_NONE, 0.8f, 0.9999f).Index, 2);

	// Filtro: accion 0 imposible -> renormaliza 0.3/0.1 => 0.75/0.25.
	const bool No0[3] = { false, true, true };
	FBattleMarkovResult R = FBattleMarkov::Sample(Row, No0, INDEX_NONE, 0.8f, 0.5f);
	TestTrue(TEXT("valido"), R.bValid);
	TestEqual(TEXT("filtrada"), R.Effective[0], 0.f);
	TestTrue(TEXT("renormalizada"), FMath::IsNearlyEqual(R.Effective[1] + R.Effective[2], 1.f, 1e-4f));
	TestTrue(TEXT("0.75"), FMath::IsNearlyEqual(R.Effective[1], 0.75f, 1e-4f));
	TestEqual(TEXT("roll 0.5 -> 1"), R.Index, 1);

	// Boost >= 0.8 a la accion defensiva (indice 2) y suma 1.
	R = FBattleMarkov::Sample(Row, All, 2, 0.8f, 0.5f);
	TestTrue(TEXT("boost 0.8"), FMath::IsNearlyEqual(R.Effective[2], 0.8f, 1e-4f));
	TestTrue(TEXT("suma 1 tras boost"), FMath::IsNearlyEqual(R.Effective[0] + R.Effective[1] + R.Effective[2], 1.f, 1e-4f));
	// Boost no elegible: no se aplica.
	const bool No2[3] = { true, true, false };
	R = FBattleMarkov::Sample(Row, No2, 2, 0.8f, 0.5f);
	TestEqual(TEXT("sin boost si no elegible"), R.Effective[2], 0.f);

	// Datos invalidos y todo filtrado.
	const float Bad[3] = { -1.f, 0.5f, 0.5f };
	TestFalse(TEXT("fila invalida"), FBattleMarkov::Sample(Bad, All, INDEX_NONE, 0.8f, 0.5f).bValid);
	const float NaN[3] = { NAN, 0.5f, 0.5f };
	TestFalse(TEXT("NaN"), FBattleMarkov::Sample(NaN, All, INDEX_NONE, 0.8f, 0.5f).bValid);
	const bool None[3] = { false, false, false };
	TestFalse(TEXT("todo filtrado"), FBattleMarkov::Sample(Row, None, INDEX_NONE, 0.8f, 0.5f).bValid);

	// Distribucion aproximada con muestreo suficiente (sin fijar un % exacto).
	FRandomStream Rng(1234);
	int32 Counts[3] = {};
	const int32 N = 20000;
	for (int32 i = 0; i < N; ++i) ++Counts[FBattleMarkov::Sample(Row, All, INDEX_NONE, 0.8f, Rng.FRand()).Index];
	TestTrue(TEXT("~60%"), FMath::Abs(Counts[0] / (float)N - 0.6f) < 0.02f);
	TestTrue(TEXT("~30%"), FMath::Abs(Counts[1] / (float)N - 0.3f) < 0.02f);
	TestTrue(TEXT("~10%"), FMath::Abs(Counts[2] / (float)N - 0.1f) < 0.02f);
	return true;
}

#endif
