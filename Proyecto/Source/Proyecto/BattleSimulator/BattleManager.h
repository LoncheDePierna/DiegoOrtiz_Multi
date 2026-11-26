#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleSimulator/BattleTypes.h"
#include "BattleManager.generated.h"

class ABattleUnit;
class UStateTree;
class UDataTable;
class UEnvQuery;
class UStaticMeshComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBattleCountsChanged, int32 /*Blue*/, int32 /*Red*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBattleMessage, const FString&);

/** Arena (geometria), zonas de aparicion, registro de unidades, conteos y limpieza. */
UCLASS()
class PROYECTO_API ABattleManager : public AActor
{
	GENERATED_BODY()

public:
	ABattleManager();

	static ABattleManager* Get(const UWorld* World);

	// --- API de juego ---
	ABattleUnit* SpawnUnit(EBattleTeam Team, EBattleArchetype Archetype);
	void ClearArena();
	void UnregisterUnit(ABattleUnit* Unit);
	int32 GetCount(EBattleTeam Team) const;
	int32 GetTotalAlive() const { return Units.Num(); }
	const TArray<TWeakObjectPtr<ABattleUnit>>& GetUnits() const { return Units; }

	// --- Consultas para IA (registro, sin barridos globales) ---
	ABattleUnit* FindWoundedAlly(const ABattleUnit* Healer, float Radius) const;
	ABattleUnit* FindEscortAlly(const ABattleUnit* Unit, float Radius) const;
	bool GetSearchPoint(EBattleTeam Team, FVector& OutLocation) const;
	/** Punto de camara sugerido (centro de la arena). */
	FVector GetArenaCenter() const { return GetActorLocation(); }

	UStateTree* GetStateTree(EBattleArchetype A) const;
	UDataTable* GetMarkovTable(EBattleArchetype A) const;

	FBattleCountsChanged OnCountsChanged;
	FBattleMessage OnMessage;

	// --- Configuracion (se asigna en el mapa por Battle.BuildAssets) ---
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UStateTree> MeleeTree;
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UStateTree> RangedTree;
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UStateTree> HealerTree;
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UDataTable> MarkovMelee;
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UDataTable> MarkovRanged;
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UDataTable> MarkovHealer;
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UEnvQuery> CoverQuery;
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UEnvQuery> FlankQuery;
	UPROPERTY(EditAnywhere, Category = "Battle|AI") TObjectPtr<UEnvQuery> RetreatQuery;

	UPROPERTY(EditAnywhere, Category = "Battle") TSubclassOf<ABattleUnit> UnitClass;
	UPROPERTY(EditAnywhere, Category = "Battle") int32 MaxAliveUnits = 60;
	UPROPERTY(EditAnywhere, Category = "Battle") float SpawnMinSeparation = 100.f;

	// Medidas de arena (cm). El eje largo (Y) va de azul (-Y) a rojo (+Y).
	UPROPERTY(EditAnywhere, Category = "Battle|Arena") FVector2D ArenaHalfSize = FVector2D(1275.f, 1925.f); // X,Y
	UPROPERTY(EditAnywhere, Category = "Battle|Arena") FVector2D ZoneHalfSize = FVector2D(1100.f, 350.f);
	UPROPERTY(EditAnywhere, Category = "Battle|Arena") float ZoneCenterY = 1500.f;
	static constexpr float ArenaOffsetX = 200.f; // el area jugable esta desplazada hacia el fondo

protected:
	virtual void BeginPlay() override;
	virtual void PostRegisterAllComponents() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FVector RandomPointInZone(EBattleTeam Team) const;
	void BroadcastCounts();
	void ApplyArenaColors();
	void Broadcast(const FString& Msg) { OnMessage.Broadcast(Msg); }

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Floor;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Walls;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Obstacles;
	// Decoracion del campo (solo visual salvo troncos/rocas/pacas, que ya estan en Obstacles).
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Trunks;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Foliage;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Rocks;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Bales;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Stripes;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BlockEdges;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> OuterGround;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> DecoTrunks;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> DecoFoliage;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BlueZoneMark;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RedZoneMark;

	TArray<TWeakObjectPtr<ABattleUnit>> Units;
	static TWeakObjectPtr<ABattleManager> Instance;
};
