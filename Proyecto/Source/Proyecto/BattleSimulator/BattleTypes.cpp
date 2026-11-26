#include "BattleSimulator/BattleTypes.h"

// Estadisticas base de cada arquetipo (vida, velocidad, alcance, municion...).
FBattleStats FBattleStats::ForArchetype(EBattleArchetype Archetype)
{
	FBattleStats S;
	switch (Archetype)
	{
	case EBattleArchetype::Melee:
		S.MaxHealth = 120.f; S.Speed = 350.f; S.ActionAmount = 32.f; S.ActionInterval = 0.9f;
		S.Windup = 0.2f; S.MinRange = 0.f; S.MaxRange = 170.f; S.Magazine = 0;
		break;
	case EBattleArchetype::Ranged:
		S.MaxHealth = 85.f; S.Speed = 300.f; S.ActionAmount = 24.f; S.ActionInterval = 0.8f;
		S.Windup = 0.f; S.MinRange = 350.f; S.MaxRange = 1100.f; S.Magazine = 6; S.ReloadTime = 1.6f;
		break;
	case EBattleArchetype::Healer:
	default:
		S.MaxHealth = 75.f; S.Speed = 320.f; S.ActionAmount = 10.f; S.ActionInterval = 1.2f;
		S.Windup = 0.25f; S.MinRange = 0.f; S.MaxRange = 450.f; S.Magazine = 0;
		break;
	}
	return S;
}

// Utilidades: nombres para depuracion y relacion entre arquetipos y tacticas.
namespace BattleNames
{
	const TCHAR* TeamName(EBattleTeam Team) { return Team == EBattleTeam::Blue ? TEXT("Blue") : TEXT("Red"); }

	const TCHAR* ArchetypeName(EBattleArchetype A)
	{
		switch (A)
		{
		case EBattleArchetype::Melee: return TEXT("Melee");
		case EBattleArchetype::Ranged: return TEXT("Ranged");
		default: return TEXT("Healer");
		}
	}

	const TCHAR* TacticName(EBattleTactic T)
	{
		switch (T)
		{
		case EBattleTactic::Attack: return TEXT("Attack");
		case EBattleTactic::Flank: return TEXT("Flank");
		case EBattleTactic::Retreat: return TEXT("Retreat");
		case EBattleTactic::Shoot: return TEXT("Shoot");
		case EBattleTactic::Cover: return TEXT("Cover");
		case EBattleTactic::Heal: return TEXT("Heal");
		case EBattleTactic::Escort: return TEXT("Escort");
		case EBattleTactic::Reload: return TEXT("Reload");
		case EBattleTactic::Pursue: return TEXT("Pursue");
		default: return TEXT("None");
		}
	}

	// Las 3 tacticas de cada arquetipo, en el orden de las columnas Markov.
	EBattleTactic MarkovOption(EBattleArchetype A, int32 Index)
	{
		static const EBattleTactic Melee[3] = { EBattleTactic::Attack, EBattleTactic::Flank, EBattleTactic::Retreat };
		static const EBattleTactic Ranged[3] = { EBattleTactic::Shoot, EBattleTactic::Flank, EBattleTactic::Cover };
		static const EBattleTactic Healer[3] = { EBattleTactic::Heal, EBattleTactic::Escort, EBattleTactic::Retreat };
		if (Index < 0 || Index > 2) return EBattleTactic::None;
		switch (A)
		{
		case EBattleArchetype::Melee: return Melee[Index];
		case EBattleArchetype::Ranged: return Ranged[Index];
		default: return Healer[Index];
		}
	}

	// Operacion inversa: de tactica a indice de la matriz.
	int32 MarkovIndex(EBattleArchetype A, EBattleTactic T)
	{
		for (int32 i = 0; i < 3; ++i)
		{
			if (MarkovOption(A, i) == T) return i;
		}
		return INDEX_NONE;
	}

	// Tactica con la que arranca la cadena (el healer arranca en Escort).
	EBattleTactic InitialTactic(EBattleArchetype A) { return MarkovOption(A, 0) == EBattleTactic::Heal ? EBattleTactic::Escort : MarkovOption(A, 0); }
}

