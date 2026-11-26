#include "BattleSimulator/BattleManager.h"
#include "BattleSimulator/BattleUnit.h"
#include "BattleSimulator/BattleAIController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "UObject/ConstructorHelpers.h"

TWeakObjectPtr<ABattleManager> ABattleManager::Instance;

ABattleManager::ABattleManager()
{
	PrimaryActorTick.bCanEverTick = false;
	UnitClass = ABattleUnit::StaticClass();
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto Make = [&](const TCHAR* Name, const FVector& Loc, const FVector& Scale, bool bNav) {
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetStaticMesh(Cube.Object);
		C->SetRelativeLocation(Loc);
		C->SetRelativeScale3D(Scale);
		C->SetMobility(EComponentMobility::Static);
		C->SetCanEverAffectNavigation(bNav);
		if (!bNav)
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		else
		{
			C->SetCollisionProfileName(TEXT("BlockAll"));
		}
		return C;
	};

	// Suelo 5000x3500 (X profundidad 3500, Y ancho 5000), cara superior en z=0.
	Floor = Make(TEXT("Floor"), FVector(0, 0, -10), FVector(35.f, 50.f, 0.2f), true);
	// Limites invisibles (altura 300, espesor 50): bloquean paso y navmesh dentro de lo que ve la camara.
	// Area jugable: X -1075..1475, Y -1925..1925.
	Walls.Add(Make(TEXT("WallN"), FVector(1500, 0, 150), FVector(0.5f, 39.5f, 3.f), true));
	Walls.Add(Make(TEXT("WallS"), FVector(-1100, 0, 150), FVector(0.5f, 39.5f, 3.f), true));
	Walls.Add(Make(TEXT("WallE"), FVector(200, 1950, 150), FVector(26.5f, 0.5f, 3.f), true));
	Walls.Add(Make(TEXT("WallW"), FVector(200, -1950, 150), FVector(26.5f, 0.5f, 3.f), true));
	for (UStaticMeshComponent* W : Walls) W->SetVisibility(false);
	// Obstaculos: bloques que ocultan a una unidad; rutas alternativas alrededor.
	Obstacles.Add(Make(TEXT("Obs0"), FVector(0, 0, 150), FVector(3.f, 3.f, 3.f), true));
	Obstacles.Add(Make(TEXT("Obs1"), FVector(-650, -750, 150), FVector(2.5f, 5.f, 3.f), true));
	Obstacles.Add(Make(TEXT("Obs2"), FVector(650, -750, 150), FVector(2.5f, 5.f, 3.f), true));
	Obstacles.Add(Make(TEXT("Obs3"), FVector(-650, 750, 150), FVector(2.5f, 5.f, 3.f), true));
	Obstacles.Add(Make(TEXT("Obs4"), FVector(650, 750, 150), FVector(2.5f, 5.f, 3.f), true));
	// Contorno toon de los bloques: el material solo oscurece siluetas curvas, asi que las aristas se dibujan aparte.
	for (int32 b = 0; b < 5; ++b)
	{
		const FVector Center = Obstacles[b]->GetRelativeLocation();
		const FVector Half = Obstacles[b]->GetRelativeScale3D() * 50.f;
		const float Thick = 9.f;
		int32 N = 0;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				FVector Offset = FVector::ZeroVector;
				Offset[(Axis + 1) % 3] = (Corner & 1 ? 1.f : -1.f) * Half[(Axis + 1) % 3];
				Offset[(Axis + 2) % 3] = (Corner & 2 ? 1.f : -1.f) * Half[(Axis + 2) % 3];
				FVector Size(Thick);
				Size[Axis] = Half[Axis] * 2.f + Thick;
				BlockEdges.Add(Make(*FString::Printf(TEXT("BlockEdge%d_%d"), b, N++), Center + Offset, Size / 100.f, false));
			}
		}
	}
	// Campo: bandas de cesped segadas (solo visuales, bajo las marcas de zona).
	for (int32 i = 0; i < 7; ++i)
	{
		UStaticMeshComponent* S = Make(*FString::Printf(TEXT("Stripe%d"), i), FVector(-1500.f + i * 500.f, 0, 0.5f), FVector(5.f, 50.f, 0.01f), false);
		Stripes.Add(S);
	}
	// Arboles: tronco con colision + copa esferica sin colision (las unidades pasan por debajo).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sph(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	const FVector2D Trees[] = { {1350, -1230}, {1350, 1230}, {-1300, -1460}, {-1300, 1460}, {360, -960}, {360, 960}, {-420, -530}, {-420, 530}, {900, 0}, {-900, 0} };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Trees); ++i)
	{
		UStaticMeshComponent* T = Make(*FString::Printf(TEXT("Trunk%d"), i), FVector(Trees[i].X, Trees[i].Y, 125.f), FVector(0.8f, 0.8f, 2.5f), true);
		T->SetStaticMesh(Cyl.Object);
		Trunks.Add(T); Obstacles.Add(T);
		UStaticMeshComponent* F = Make(*FString::Printf(TEXT("Foliage%d"), i), FVector(Trees[i].X, Trees[i].Y, 330.f), FVector(3.2f, 3.2f, 2.8f), false);
		F->SetStaticMesh(Sph.Object);
		Foliage.Add(F);
	}
	// Rocas (esferas achatadas) y pacas de heno (cilindros) como cobertura baja.
	const FVector Rks[] = { {-500, 0, 0}, {500, 0, 0}, {925, -850, 0}, {925, 850, 0}, {-925, -850, 0}, {-925, 850, 0} };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Rks); ++i)
	{
		UStaticMeshComponent* R = Make(*FString::Printf(TEXT("Rock%d"), i), FVector(Rks[i].X, Rks[i].Y, 55.f), FVector(2.4f, 1.8f + 0.2f * (i % 3), 1.5f), true);
		R->SetStaticMesh(Sph.Object);
		Rocks.Add(R); Obstacles.Add(R);
	}
	const FVector2D Bls[] = { {245, -533}, {245, 533}, {-230, -900}, {-230, 900}, {-1350, 0}, {1350, 0} };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Bls); ++i)
	{
		UStaticMeshComponent* B = Make(*FString::Printf(TEXT("Bale%d"), i), FVector(Bls[i].X, Bls[i].Y, 55.f), FVector(1.8f, 1.8f, 1.1f), true);
		B->SetStaticMesh(Cyl.Object);
		Bales.Add(B); Obstacles.Add(B);
	}
	// Exterior (solo visual): pradera bajo la arena y arboles alrededor, para no ver el vacio negro.
	OuterGround = Make(TEXT("OuterGround"), FVector(0, 0, -40), FVector(300.f, 300.f, 0.2f), false);
	const FVector2D Deco[] = {
		{-1500, -2950}, {-850, -3250}, {-250, -2880}, {400, -3150}, {1000, -2900}, {1650, -3300}, {2250, -2950},
		{-1500, 2950}, {-850, 3250}, {-250, 2880}, {400, 3150}, {1000, 2900}, {1650, 3300}, {2250, 2950},
		{2150, -2100}, {2450, -1350}, {2100, -650}, {2400, 100}, {2150, 800}, {2500, 1500}, {2100, 2200},
		{3000, -2600}, {3100, -900}, {2950, 500}, {3050, 1900}, {2900, 3500}, {2900, -3600}, {200, -3800}, {200, 3800} };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Deco); ++i)
	{
		const float K = 0.85f + 0.15f * (i % 4); // tamanos variados
		UStaticMeshComponent* T = Make(*FString::Printf(TEXT("DecoTrunk%d"), i), FVector(Deco[i].X, Deco[i].Y, 125.f * K - 30.f), FVector(0.8f * K, 0.8f * K, 2.5f * K), false);
		T->SetStaticMesh(Cyl.Object);
		DecoTrunks.Add(T);
		UStaticMeshComponent* F = Make(*FString::Printf(TEXT("DecoFoliage%d"), i), FVector(Deco[i].X, Deco[i].Y, 330.f * K - 30.f), FVector(3.2f * K, 3.2f * K, 2.8f * K), false);
		F->SetStaticMesh(Sph.Object);
		DecoFoliage.Add(F);
	}
	// Marcas de zonas de aparicion (solo visuales).
	BlueZoneMark = Make(TEXT("BlueZone"), FVector(ArenaOffsetX, -ZoneCenterY, 1), FVector(23.f, 7.f, 0.02f), false);
	RedZoneMark = Make(TEXT("RedZone"), FVector(ArenaOffsetX, ZoneCenterY, 1), FVector(23.f, 7.f, 0.02f), false);
}

ABattleManager* ABattleManager::Get(const UWorld* World)
{
	if (Instance.IsValid() && Instance->GetWorld() == World) return Instance.Get();
	if (!World) return nullptr;
	for (TActorIterator<ABattleManager> It(World); It; ++It)
	{
		Instance = *It;
		return *It;
	}
	return nullptr;
}

void ABattleManager::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	if (!IsTemplate()) ApplyArenaColors(); // tambien al cargar el mapa en el editor, sin dar Play
}

void ABattleManager::BeginPlay()
{
	Super::BeginPlay();
	Instance = this;
	ApplyArenaColors(); // por si el material no estaba disponible al registrar
	// El navmesh guardado en el mapa puede ser anterior a los limites actuales: se regenera al jugar.
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld())) Nav->Build();
}

void ABattleManager::ApplyArenaColors()
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto Tint = [&](UStaticMeshComponent* C, const FLinearColor& Col) {
		if (!C || !Base) return;
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), Col);
		C->SetMaterial(0, M);
	};
	// Material toon si existe (Battle.BuildToon); si no, el material basico.
	if (UMaterialInterface* Toon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BattleSimulator/M_Toon.M_Toon"), nullptr, LOAD_NoWarn)) Base = Toon;
	Tint(Floor, FLinearColor(0.07f, 0.3f, 0.05f));
	for (int32 i = 0; i < Stripes.Num(); ++i) Tint(Stripes[i], (i % 2) ? FLinearColor(0.1f, 0.38f, 0.07f) : FLinearColor(0.06f, 0.26f, 0.04f));
	for (auto& O : Obstacles) Tint(O, FLinearColor(0.85f, 0.22f, 0.01f)); // bloques naranjas
	for (auto& E : BlockEdges) Tint(E, FLinearColor(0.07f, 0.015f, 0.002f));
	for (auto& T : Trunks) Tint(T, FLinearColor(0.22f, 0.1f, 0.04f));
	for (auto& F : Foliage) Tint(F, FLinearColor(0.04f, 0.4f, 0.06f));
	for (auto& R : Rocks) Tint(R, FLinearColor(0.35f, 0.35f, 0.38f));
	for (auto& B : Bales) Tint(B, FLinearColor(0.75f, 0.55f, 0.12f));
	Tint(OuterGround, FLinearColor(0.045f, 0.22f, 0.035f));
	for (auto& T : DecoTrunks) Tint(T, FLinearColor(0.22f, 0.1f, 0.04f));
	for (int32 i = 0; i < DecoFoliage.Num(); ++i) Tint(DecoFoliage[i], (i % 3) ? FLinearColor(0.025f, 0.3f, 0.05f) : FLinearColor(0.07f, 0.42f, 0.05f));
	Tint(BlueZoneMark, FLinearColor(0.02f, 0.12f, 0.45f));
	Tint(RedZoneMark, FLinearColor(0.45f, 0.05f, 0.03f));
}

void ABattleManager::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Instance.Get() == this) Instance = nullptr;
	Super::EndPlay(Reason);
}

UStateTree* ABattleManager::GetStateTree(EBattleArchetype A) const
{
	return A == EBattleArchetype::Melee ? MeleeTree.Get() : (A == EBattleArchetype::Ranged ? RangedTree.Get() : HealerTree.Get());
}

UDataTable* ABattleManager::GetMarkovTable(EBattleArchetype A) const
{
	return A == EBattleArchetype::Melee ? MarkovMelee.Get() : (A == EBattleArchetype::Ranged ? MarkovRanged.Get() : MarkovHealer.Get());
}

int32 ABattleManager::GetCount(EBattleTeam Team) const
{
	int32 N = 0;
	for (const TWeakObjectPtr<ABattleUnit>& U : Units) if (U.IsValid() && U->Team == Team) ++N;
	return N;
}

void ABattleManager::BroadcastCounts()
{
	OnCountsChanged.Broadcast(GetCount(EBattleTeam::Blue), GetCount(EBattleTeam::Red));
}

FVector ABattleManager::RandomPointInZone(EBattleTeam Team) const
{
	const float CY = (Team == EBattleTeam::Blue ? -ZoneCenterY : ZoneCenterY);
	return GetActorLocation() + FVector(ArenaOffsetX + FMath::FRandRange(-ZoneHalfSize.X, ZoneHalfSize.X), CY + FMath::FRandRange(-ZoneHalfSize.Y, ZoneHalfSize.Y), 0.f);
}

ABattleUnit* ABattleManager::SpawnUnit(EBattleTeam Team, EBattleArchetype Archetype)
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	Units.RemoveAll([](const TWeakObjectPtr<ABattleUnit>& P) { return !P.IsValid() || !P->IsAlive(); });
	if (Units.Num() >= MaxAliveUnits)
	{
		Broadcast(FString::Printf(TEXT("Máximo de tropas alcanzado (%d)"), MaxAliveUnits));
		return nullptr;
	}

	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const float HalfHeight = 88.f;
	FVector Found = FVector::ZeroVector;
	bool bFound = false;
	for (int32 Attempt = 0; Attempt < 40 && !bFound; ++Attempt)
	{
		FVector P = RandomPointInZone(Team);
		if (Nav)
		{
			FNavLocation NL;
			if (!Nav->ProjectPointToNavigation(P, NL, FVector(150.f, 150.f, 300.f))) continue;
			P = NL.Location;
		}
		bool bFree = true;
		for (const TWeakObjectPtr<ABattleUnit>& U : Units)
		{
			if (U.IsValid() && FVector::Dist2D(U->GetActorLocation(), P) < SpawnMinSeparation) { bFree = false; break; }
		}
		if (bFree) { Found = P; bFound = true; }
	}
	if (!bFound)
	{
		Broadcast(TEXT("Zona de aparición ocupada"));
		return nullptr;
	}

	const FRotator Rot(0.f, Team == EBattleTeam::Blue ? 90.f : -90.f, 0.f);
	const FTransform T(Rot, Found + FVector(0, 0, HalfHeight + 2.f));
	ABattleUnit* Unit = World->SpawnActorDeferred<ABattleUnit>(UnitClass ? UnitClass.Get() : ABattleUnit::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Unit) return nullptr;
	Unit->ConfigureUnit(Team, Archetype); // equipo/arquetipo antes de percepcion e IA
	Unit->FinishSpawning(T);
	Units.Add(Unit);
	BroadcastCounts();
	return Unit;
}

void ABattleManager::UnregisterUnit(ABattleUnit* Unit)
{
	Units.Remove(Unit);
	BroadcastCounts();
}

void ABattleManager::ClearArena()
{
	if (UWorld* World = GetWorld())
	{
		TArray<ABattleUnit*> All;
		for (TActorIterator<ABattleUnit> It(World); It; ++It) All.Add(*It);
		Units.Reset();
		for (ABattleUnit* U : All)
		{
			if (IsValid(U)) U->Destroy(); // sin pasar por muerte: no hay kills ni eventos de dano
		}
	}
	BroadcastCounts();
}

ABattleUnit* ABattleManager::FindWoundedAlly(const ABattleUnit* Healer, float Radius) const
{
	ABattleUnit* Best = nullptr;
	float BestFrac = 2.f, BestDist = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<ABattleUnit>& P : Units)
	{
		ABattleUnit* U = P.Get();
		if (!U || U == Healer || !U->IsAlive() || U->Team != Healer->Team) continue;
		const float Frac = U->GetHealthNormalized();
		if (Frac >= 0.999f) continue;
		const float D = FVector::Dist2D(U->GetActorLocation(), Healer->GetActorLocation());
		if (D > Radius) continue;
		if (Frac < BestFrac - KINDA_SMALL_NUMBER || (FMath::Abs(Frac - BestFrac) <= KINDA_SMALL_NUMBER && D < BestDist))
		{
			Best = U; BestFrac = Frac; BestDist = D;
		}
	}
	return Best;
}

ABattleUnit* ABattleManager::FindEscortAlly(const ABattleUnit* Unit, float Radius) const
{
	ABattleUnit* Best = nullptr;
	float BestDist = Radius;
	for (const TWeakObjectPtr<ABattleUnit>& P : Units)
	{
		ABattleUnit* U = P.Get();
		if (!U || U == Unit || !U->IsAlive() || U->Team != Unit->Team || U->Archetype == EBattleArchetype::Healer) continue;
		const float D = FVector::Dist2D(U->GetActorLocation(), Unit->GetActorLocation());
		if (D < BestDist) { Best = U; BestDist = D; }
	}
	return Best;
}

bool ABattleManager::GetSearchPoint(EBattleTeam Team, FVector& Out) const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// Centro o mitad rival segun la geometria; no usa posiciones enemigas.
	const float Dir = Team == EBattleTeam::Blue ? 1.f : -1.f;
	const bool bCenter = FMath::FRand() < 0.5f;
	const float Y = bCenter ? FMath::FRandRange(-700.f, 700.f) : Dir * FMath::FRandRange(300.f, ArenaHalfSize.Y - 300.f);
	FVector P = GetActorLocation() + FVector(ArenaOffsetX + FMath::FRandRange(-ArenaHalfSize.X + 200.f, ArenaHalfSize.X - 200.f), Y, 0.f);
	if (Nav)
	{
		FNavLocation NL;
		if (!Nav->ProjectPointToNavigation(P, NL, FVector(200.f, 200.f, 300.f))) return false;
		P = NL.Location;
	}
	Out = P;
	return true;
}
