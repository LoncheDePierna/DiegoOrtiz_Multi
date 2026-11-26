// Arnes de pruebas por consola. Uso (juego o PIE): Battle.AutoTest <unidades=24> <segundos=30> <semilla=0> [quit]
// Genera tropas alternando equipos/arquetipos, mide FPS y escribe un resumen "[AUTOTEST]" en el log.
#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Misc/App.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "BattleSimulator/BattleManager.h"
#include "BattleSimulator/BattleUnit.h"
#include "BattleSimulator/BattleTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogBattleTest, Log, All);

namespace
{
	struct FAutoTestState
	{
		int32 Target = 24;
		float Duration = 30.f;
		int32 Spawned = 0;
		int32 Samples = 0;
		double SumDt = 0.0;
		double MaxDt = 0.0;
		float Elapsed = 0.f;
		bool bQuit = false;
		bool bShot = false;
		bool bShotDone = false;
		bool bRunning = false;
		FTimerHandle SpawnTimer, SampleTimer;
	};
	FAutoTestState GState;

	void Finish(UWorld* World)
	{
		World->GetTimerManager().ClearTimer(GState.SampleTimer);
		ABattleManager* M = ABattleManager::Get(World);
		int32 Cnt[2][3] = {};
		if (M)
		{
			for (const TWeakObjectPtr<ABattleUnit>& P : M->GetUnits())
				if (P.IsValid()) ++Cnt[(int32)P->Team][(int32)P->Archetype];
		}
		{
			TMap<FString, int32> Hist;
			if (M) for (const TWeakObjectPtr<ABattleUnit>& P : M->GetUnits()) if (P.IsValid()) Hist.FindOrAdd(FString::Printf(TEXT("%s:%s"), BattleNames::ArchetypeName(P->Archetype), *P->ActionLabel))++;
			FString H; for (auto& KV : Hist) H += FString::Printf(TEXT("%s=%d "), *KV.Key, KV.Value);
			UE_LOG(LogBattleTest, Display, TEXT("[AUTOTEST] labels %s"), *H);
		}
		const double AvgDt = GState.Samples > 0 ? GState.SumDt / GState.Samples : 0.0;
		UE_LOG(LogBattleTest, Display, TEXT("[AUTOTEST] units_spawned=%d duration=%.1fs avg_fps=%.1f min_fps=%.1f max_frame_ms=%.1f samples=%d"),
			GState.Spawned, GState.Elapsed, AvgDt > 0 ? 1.0 / AvgDt : 0.0, GState.MaxDt > 0 ? 1.0 / GState.MaxDt : 0.0, GState.MaxDt * 1000.0, GState.Samples);
		UE_LOG(LogBattleTest, Display, TEXT("[AUTOTEST] alive Blue(M/R/H)=%d/%d/%d Red(M/R/H)=%d/%d/%d"), Cnt[0][0], Cnt[0][1], Cnt[0][2], Cnt[1][0], Cnt[1][1], Cnt[1][2]);
		UE_LOG(LogBattleTest, Display, TEXT("[AUTOTEST] strikes=%d shots=%d heals=%d reloads=%d stuns=%d deaths=%d damage=%.0f healed=%.0f"),
			FBattleTelemetry::Strikes, FBattleTelemetry::Shots, FBattleTelemetry::Heals, FBattleTelemetry::Reloads, FBattleTelemetry::Stuns, FBattleTelemetry::Deaths, FBattleTelemetry::Damage, FBattleTelemetry::Healed);
		GState.bRunning = false;
		if (GState.bQuit) UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
	}

	void Run(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || GState.bRunning) return;
		ABattleManager* M = ABattleManager::Get(World);
		if (!M) { UE_LOG(LogBattleTest, Error, TEXT("[AUTOTEST] No hay BattleManager en el mapa")); return; }
		GState = FAutoTestState();
		GState.Target = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 24;
		GState.Duration = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 30.f;
		const int32 Seed = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 0;
		GState.bQuit = Args.Contains(TEXT("quit"));
		GState.bShot = Args.Contains(TEXT("shot"));
		GState.bRunning = true;
		if (Seed != 0) FMath::RandInit(Seed);
		FBattleTelemetry::Reset();
		M->MaxAliveUnits = FMath::Max(M->MaxAliveUnits, GState.Target);
		UE_LOG(LogBattleTest, Display, TEXT("[AUTOTEST] inicio target=%d duration=%.0f seed=%d"), GState.Target, GState.Duration, Seed);

		// Aparicion escalonada (como pulsaciones rapidas): una unidad cada 0.15 s.
		World->GetTimerManager().SetTimer(GState.SpawnTimer, FTimerDelegate::CreateLambda([World]() {
			ABattleManager* Mgr = ABattleManager::Get(World);
			if (!Mgr || GState.Spawned >= GState.Target) { World->GetTimerManager().ClearTimer(GState.SpawnTimer); return; }
			const int32 i = GState.Spawned++;
			Mgr->SpawnUnit((EBattleTeam)(i % 2), (EBattleArchetype)((i / 2) % 3));
		}), 0.15f, true);

		World->GetTimerManager().SetTimer(GState.SampleTimer, FTimerDelegate::CreateLambda([World]() {
			const double Dt = FApp::GetDeltaTime();
			GState.SumDt += Dt; GState.MaxDt = FMath::Max(GState.MaxDt, Dt); ++GState.Samples;
			GState.Elapsed += 0.25f;
			if (GState.bShot && !GState.bShotDone && GState.Elapsed >= GState.Duration * 0.5f)
			{
				GState.bShotDone = true;
				if (APlayerController* PC = World->GetFirstPlayerController()) PC->ConsoleCommand(TEXT("HighResShot 1600x900"));
			}
			if (GState.Elapsed >= GState.Duration) Finish(World);
		}), 0.25f, true);
	}

	FAutoConsoleCommandWithWorldAndArgs GAutoTestCmd(TEXT("Battle.AutoTest"),
		TEXT("Battle.AutoTest <unidades> <segundos> <semilla> [quit]: prueba de estabilidad con log [AUTOTEST]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
