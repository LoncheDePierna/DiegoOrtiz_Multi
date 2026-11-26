#include "BattleSimulator/BattleMarkov.h"

bool FBattleMarkov::ValidateRow(const float Row[3], FString& OutError)
{
	float Sum = 0.f;
	for (int32 i = 0; i < 3; ++i)
	{
		if (!FMath::IsFinite(Row[i]) || Row[i] < 0.f)
		{
			OutError = FString::Printf(TEXT("peso %d invalido (%f)"), i, Row[i]);
			return false;
		}
		Sum += Row[i];
	}
	if (Sum <= KINDA_SMALL_NUMBER)
	{
		OutError = TEXT("suma de pesos no positiva");
		return false;
	}
	return true;
}

void FBattleMarkov::GetDefaultRow(EBattleArchetype Archetype, int32 CurrentIndex, float OutRow[3])
{
	// Filas = ultimo estado ejecutado; columnas = proxima accion (orden de BattleNames::MarkovOption).
	static const float Melee[3][3] = { { 0.60f, 0.30f, 0.10f }, { 0.70f, 0.20f, 0.10f }, { 0.50f, 0.30f, 0.20f } };
	static const float Ranged[3][3] = { { 0.55f, 0.30f, 0.15f }, { 0.65f, 0.20f, 0.15f }, { 0.35f, 0.45f, 0.20f } };
	static const float Healer[3][3] = { { 0.60f, 0.25f, 0.15f }, { 0.45f, 0.45f, 0.10f }, { 0.35f, 0.40f, 0.25f } };
	const int32 Row = FMath::Clamp(CurrentIndex, 0, 2);
	const float(*M)[3] = Archetype == EBattleArchetype::Melee ? Melee : (Archetype == EBattleArchetype::Ranged ? Ranged : Healer);
	for (int32 i = 0; i < 3; ++i) OutRow[i] = M[Row][i];
}

void FBattleMarkov::GetRow(const UDataTable* Table, EBattleArchetype Archetype, EBattleTactic Current, float OutRow[3], FString* OutSource)
{
	int32 CurrentIndex = BattleNames::MarkovIndex(Archetype, Current);
	if (CurrentIndex == INDEX_NONE)
	{
		// Estados no Markov (Reload, Pursue, None): usar el estado inicial del arquetipo.
		CurrentIndex = BattleNames::MarkovIndex(Archetype, BattleNames::InitialTactic(Archetype));
		if (CurrentIndex == INDEX_NONE) CurrentIndex = 0;
	}
	if (Table)
	{
		const FName RowName(BattleNames::TacticName(BattleNames::MarkovOption(Archetype, CurrentIndex)));
		if (const FBattleMarkovRow* Found = Table->FindRow<FBattleMarkovRow>(RowName, TEXT("BattleMarkov"), false))
		{
			float Tmp[3] = { Found->W0, Found->W1, Found->W2 };
			FString Err;
			if (ValidateRow(Tmp, Err))
			{
				for (int32 i = 0; i < 3; ++i) OutRow[i] = Tmp[i];
				if (OutSource) *OutSource = Table->GetName();
				return;
			}
			UE_LOG(LogTemp, Warning, TEXT("BattleMarkov: fila %s invalida en %s: %s; usando valores por defecto"), *RowName.ToString(), *Table->GetName(), *Err);
		}
	}
	GetDefaultRow(Archetype, CurrentIndex, OutRow);
	if (OutSource) *OutSource = TEXT("Default");
}

FBattleMarkovResult FBattleMarkov::Sample(const float Row[3], const bool Eligible[3], int32 BoostIndex, float MinBoost, float Roll)
{
	FBattleMarkovResult R;
	R.Roll = FMath::Clamp(Roll, 0.f, 0.99999994f);

	FString Err;
	if (!ValidateRow(Row, Err))
	{
		R.Note = TEXT("Fila invalida: ") + Err;
		return R;
	}

	float W[3];
	for (int32 i = 0; i < 3; ++i) W[i] = Row[i];

	// Descartar imposibles y normalizar.
	float Sum = 0.f;
	for (int32 i = 0; i < 3; ++i)
	{
		if (!Eligible[i]) W[i] = 0.f;
		Sum += W[i];
	}
	int32 EligibleCount = 0;
	for (int32 i = 0; i < 3; ++i) if (Eligible[i]) ++EligibleCount;
	if (EligibleCount == 0)
	{
		R.Note = TEXT("Ninguna accion elegible");
		return R;
	}
	if (Sum <= KINDA_SMALL_NUMBER)
	{
		// Todas las elegibles tenian peso 0: reparto uniforme entre las elegibles.
		for (int32 i = 0; i < 3; ++i) W[i] = Eligible[i] ? 1.f : 0.f;
		Sum = (float)EligibleCount;
		R.Note += TEXT("Pesos elegibles nulos->uniforme. ");
	}
	for (int32 i = 0; i < 3; ++i) W[i] /= Sum;

	// Modificador: probabilidad final minima para la accion potenciada (si es elegible).
	if (BoostIndex >= 0 && BoostIndex < 3)
	{
		if (!Eligible[BoostIndex])
		{
			R.Note += TEXT("Accion potenciada no elegible. ");
		}
		else if (W[BoostIndex] < MinBoost)
		{
			const float Others = 1.f - W[BoostIndex];
			const float Target = FMath::Clamp(MinBoost, 0.f, 1.f);
			if (Others <= KINDA_SMALL_NUMBER)
			{
				W[BoostIndex] = 1.f;
			}
			else
			{
				const float Scale = (1.f - Target) / Others;
				for (int32 i = 0; i < 3; ++i)
				{
					W[i] = (i == BoostIndex) ? Target : W[i] * Scale;
				}
			}
			R.Note += TEXT("Boost aplicado. ");
		}
	}

	for (int32 i = 0; i < 3; ++i) R.Effective[i] = W[i];

	// Umbrales acumulados; la ultima accion elegible cierra ante redondeo.
	float Acc = 0.f;
	int32 LastEligible = INDEX_NONE;
	for (int32 i = 0; i < 3; ++i)
	{
		if (!Eligible[i]) continue;
		LastEligible = i;
		Acc += W[i];
		if (R.Roll < Acc)
		{
			R.Index = i;
			R.bValid = true;
			return R;
		}
	}
	R.Index = LastEligible;
	R.bValid = LastEligible != INDEX_NONE;
	return R;
}
