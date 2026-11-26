#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "BattleSimulator/BattleTypes.h"
#include "BattleMarkov.generated.h"

/** Fila de una DataTable Markov. El nombre de fila es el estado actual (p. ej. "Attack"); W0..W2 son las 3 columnas del arquetipo. */
USTRUCT(BlueprintType)
struct PROYECTO_API FBattleMarkovRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) float W0 = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float W1 = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float W2 = 0.f;
};

struct PROYECTO_API FBattleMarkovResult
{
	bool bValid = false;
	int32 Index = INDEX_NONE;
	float Roll = 0.f;
	float Effective[3] = { 0.f, 0.f, 0.f };
	FString Note;
};

/** Muestreador Markov sin estado, probado por unidad en BattleSimulator.Markov.* */
struct PROYECTO_API FBattleMarkov
{
	/** Pesos finitos, no negativos y suma positiva. */
	static bool ValidateRow(const float Row[3], FString& OutError);

	/** Filas por defecto del GDD (sección 12). CurrentIndex 0..2. */
	static void GetDefaultRow(EBattleArchetype Archetype, int32 CurrentIndex, float OutRow[3]);

	/** Lee la fila de una DataTable (si existe y es valida) o recurre a la por defecto. */
	static void GetRow(const UDataTable* Table, EBattleArchetype Archetype, EBattleTactic Current, float OutRow[3], FString* OutSource = nullptr);

	/**
	 * Orden: validar -> modificadores -> descartar imposibles -> normalizar -> umbrales acumulados con UN solo Roll en [0,1).
	 * BoostIndex recibe como minimo MinBoost si es elegible (el resto se reparte proporcionalmente).
	 */
	static FBattleMarkovResult Sample(const float Row[3], const bool Eligible[3], int32 BoostIndex, float MinBoost, float Roll);
};
