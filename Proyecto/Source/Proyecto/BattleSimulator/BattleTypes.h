#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.generated.h"

UENUM(BlueprintType)
enum class EBattleTeam : uint8
{
	Blue UMETA(DisplayName = "Blue"),
	Red UMETA(DisplayName = "Red")
};

UENUM(BlueprintType)
enum class EBattleArchetype : uint8
{
	Melee UMETA(DisplayName = "Melee"),
	Ranged UMETA(DisplayName = "Ranged"),
	Healer UMETA(DisplayName = "Healer")
};

/** Estados tácticos. Las 3 columnas Markov de cada arquetipo son las 3 primeras acciones de su lista. */
UENUM(BlueprintType)
enum class EBattleTactic : uint8
{
	None,
	Attack,
	Flank,
	Retreat,
	Shoot,
	Cover,
	Heal,
	Escort,
	Reload,
	Pursue
};

/** Valores de balance iniciales (editables en BattleUnit por instancia/CDO). */
USTRUCT(BlueprintType)
struct PROYECTO_API FBattleStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxHealth = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Speed = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float ActionAmount = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float ActionInterval = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Windup = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MinRange = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxRange = 170.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Magazine = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float ReloadTime = 1.6f;

	static FBattleStats ForArchetype(EBattleArchetype Archetype);
};

namespace BattleNames
{
	PROYECTO_API const TCHAR* TeamName(EBattleTeam Team);
	PROYECTO_API const TCHAR* ArchetypeName(EBattleArchetype Archetype);
	PROYECTO_API const TCHAR* TacticName(EBattleTactic Tactic);
	/** Primera tactica Markov inicial para el arquetipo. */
	PROYECTO_API EBattleTactic InitialTactic(EBattleArchetype Archetype);
	/** Opciones Markov (3 columnas) del arquetipo. */
	PROYECTO_API EBattleTactic MarkovOption(EBattleArchetype Archetype, int32 Index);
	PROYECTO_API int32 MarkovIndex(EBattleArchetype Archetype, EBattleTactic Tactic);
}

/** Contadores globales para las pruebas (no afectan al gameplay). */
struct FBattleTelemetry
{
	inline static int32 Strikes = 0;
	inline static int32 Shots = 0;
	inline static int32 Heals = 0;
	inline static int32 Deaths = 0;
	inline static int32 Reloads = 0;
	inline static int32 Stuns = 0;
	inline static float Damage = 0.f;
	inline static float Healed = 0.f;
	static void Reset() { Strikes = Shots = Heals = Deaths = Reloads = Stuns = 0; Damage = Healed = 0.f; }
};
