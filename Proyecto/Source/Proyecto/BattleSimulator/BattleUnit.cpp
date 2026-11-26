#include "BattleSimulator/BattleUnit.h"
#include "BattleSimulator/BattleHealthComponent.h"
#include "BattleSimulator/BattleAIController.h"
#include "BattleSimulator/BattleManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UStaticMeshComponent* MakeMesh(ABattleUnit* Owner, const TCHAR* Name, UStaticMesh* Mesh, USceneComponent* Parent)
	{
		UStaticMeshComponent* C = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false);
		return C;
	}
}

ABattleUnit::ABattleUnit()
{
	PrimaryActorTick.bCanEverTick = false;
	AIControllerClass = ABattleAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->bUseRVOAvoidance = true;
	GetCharacterMovement()->AvoidanceConsiderationRadius = 160.f;
	GetCharacterMovement()->MaxWalkSpeed = 300.f;
	GetMesh()->SetHiddenInGame(true);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Health = CreateDefaultSubobject<UBattleHealthComponent>(TEXT("BattleHealth"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// El cuerpo se elige segun arquetipo en BuildPresentation (se reasigna la malla); aqui solo se crean los componentes.
	Body = MakeMesh(this, TEXT("Body"), Cyl.Object, GetCapsuleComponent());
	RingOuter = MakeMesh(this, TEXT("RingOuter"), Cyl.Object, GetCapsuleComponent());
	RingInner = MakeMesh(this, TEXT("RingInner"), Cyl.Object, GetCapsuleComponent());
	RoleA = MakeMesh(this, TEXT("RoleA"), Cube.Object, GetCapsuleComponent());
	RoleB = MakeMesh(this, TEXT("RoleB"), Cube.Object, GetCapsuleComponent());
	BarBack = MakeMesh(this, TEXT("BarBack"), Cube.Object, GetCapsuleComponent());
	BarFill = MakeMesh(this, TEXT("BarFill"), Cube.Object, GetCapsuleComponent());
	StunMark = MakeMesh(this, TEXT("StunMark"), Sphere.Object, GetCapsuleComponent());
	StunMark->SetVisibility(false);
	(void)Cone;
}

void ABattleUnit::ConfigureUnit(EBattleTeam InTeam, EBattleArchetype InArchetype)
{
	Team = InTeam;
	Archetype = InArchetype;
	Stats = FBattleStats::ForArchetype(InArchetype);
	Ammo = Stats.Magazine;
	CurrentTactic = BattleNames::InitialTactic(InArchetype);
	GetCharacterMovement()->MaxWalkSpeed = Stats.Speed;
	Health->InitHealth(Stats.MaxHealth);
}

void ABattleUnit::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Health->OnHealthChanged.AddUObject(this, &ABattleUnit::HandleHealthChanged);
	Health->OnDied.AddUObject(this, &ABattleUnit::HandleDied);
}

void ABattleUnit::BeginPlay()
{
	Super::BeginPlay();
	BuildPresentation();
	UpdateHealthBar();
}

void ABattleUnit::Destroyed()
{
	if (AController* C = GetController())
	{
		C->Destroy();
	}
	Super::Destroyed();
}

ABattleAIController* ABattleUnit::GetBattleController() const
{
	return Cast<ABattleAIController>(GetController());
}

void ABattleUnit::BuildPresentation()
{
	// Dimensiones en cm; BasicShapes miden 100 cm.
	UStaticMesh* BodyMesh = nullptr;
	FVector BodyScale(0.6f, 0.6f, 1.5f);
	switch (Archetype)
	{
	case EBattleArchetype::Melee:
		BodyMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		BodyScale = FVector(0.75f, 0.75f, 1.15f);
		break;
	case EBattleArchetype::Ranged:
		BodyMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
		BodyScale = FVector(0.7f, 0.7f, 1.35f);
		break;
	default:
		BodyMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		BodyScale = FVector(0.75f, 0.75f, 1.0f);
		break;
	}
	Body->SetStaticMesh(BodyMesh);
	BaseBodyScale = BodyScale;
	Body->SetRelativeScale3D(BodyScale);
	Body->SetRelativeLocation(FVector(0, 0, -53.f + BodyScale.Z * 50.f));

	RingOuter->SetRelativeScale3D(FVector(1.6f, 1.6f, 0.01f));
	RingOuter->SetRelativeLocation(FVector(0, 0, -86.f));
	RingInner->SetRelativeScale3D(FVector(1.32f, 1.32f, 0.012f));
	RingInner->SetRelativeLocation(FVector(0, 0, -85.6f));

	switch (Archetype)
	{
	case EBattleArchetype::Melee: // espada apuntando adelante
		RoleA->SetRelativeScale3D(FVector(1.1f, 0.05f, 0.14f));
		RoleA->SetRelativeLocation(FVector(95.f, 46.f, 5.f));
		RoleB->SetRelativeScale3D(FVector(0.08f, 0.42f, 0.08f));
		RoleB->SetRelativeLocation(FVector(40.f, 46.f, 5.f));
		break;
	case EBattleArchetype::Ranged: // arma
		RoleA->SetRelativeScale3D(FVector(0.95f, 0.08f, 0.08f));
		RoleA->SetRelativeLocation(FVector(72.f, 30.f, 12.f));
		RoleB->SetRelativeScale3D(FVector(0.4f, 0.1f, 0.18f));
		RoleB->SetRelativeLocation(FVector(25.f, 30.f, 4.f));
		break;
	default: // cruz verde encima
		RoleA->SetRelativeScale3D(FVector(0.5f, 0.14f, 0.05f));
		RoleA->SetRelativeLocation(FVector(0, 0, 100.f));
		RoleB->SetRelativeScale3D(FVector(0.14f, 0.5f, 0.05f));
		RoleB->SetRelativeLocation(FVector(0, 0, 100.f));
		break;
	}

	// ---- Personaje: piernas, cabeza, manos y armas por arquetipo (primitivas) ----
	UMaterialInterface* PartBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (UMaterialInterface* Toon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BattleSimulator/M_Toon.M_Toon"), nullptr, LOAD_NoWarn)) PartBase = Toon;
	UStaticMesh* MCube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* MCyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* MSph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	auto AddPart = [&](UStaticMesh* PartMesh, const FVector& Loc, const FVector& Scale, const FLinearColor& Col, bool bTeam = false, const FRotator& Rot = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(GetCapsuleComponent());
		C->SetStaticMesh(PartMesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false);
		C->SetRelativeLocation(Loc);
		C->SetRelativeRotation(Rot);
		C->SetRelativeScale3D(Scale);
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(PartBase, this);
		M->SetVectorParameterValue(TEXT("Color"), Col);
		C->SetMaterial(0, M);
		C->RegisterComponent();
		Extras.Add(C);
		if (bTeam) TeamPartMIDs.Add(M);
	};
	const FLinearColor Skin(0.9f, 0.68f, 0.5f), Dark(0.08f, 0.08f, 0.1f), Steel(0.8f, 0.85f, 0.9f), Gold(0.9f, 0.65f, 0.1f), Wood(0.25f, 0.12f, 0.05f);
	const float BodyTop = -53.f + BodyScale.Z * 100.f;
	AddPart(MCyl, FVector(0, 15.f, -70.f), FVector(0.17f, 0.17f, 0.36f), Dark); // piernas
	AddPart(MCyl, FVector(0, -15.f, -70.f), FVector(0.17f, 0.17f, 0.36f), Dark);
	AddPart(MSph, FVector(0, 0, BodyTop + (Archetype == EBattleArchetype::Ranged ? 2.f : 14.f)), FVector(0.42f), Skin); // cabeza
	switch (Archetype)
	{
	case EBattleArchetype::Melee:
		AddPart(MSph, FVector(34.f, 46.f, 5.f), FVector(0.18f), Skin);   // mano con espada
		AddPart(MSph, FVector(22.f, 46.f, 5.f), FVector(0.14f), Gold);   // pomo
		AddPart(MCyl, FVector(8.f, -48.f, 5.f), FVector(0.75f, 0.75f, 0.12f), FLinearColor::White, true, FRotator(0, 0, 90)); // escudo de equipo
		AddPart(MCyl, FVector(8.f, -53.f, 5.f), FVector(0.3f, 0.3f, 0.05f), Gold, false, FRotator(0, 0, 90));
		AddPart(MCyl, FVector(0, 0, BodyTop + 28.f), FVector(0.46f, 0.46f, 0.1f), FLinearColor::White, true); // casco
		break;
	case EBattleArchetype::Ranged:
		AddPart(MSph, FVector(46.f, 30.f, 8.f), FVector(0.16f), Skin);
		AddPart(MSph, FVector(24.f, 30.f, 0.f), FVector(0.16f), Skin);
		AddPart(MCube, FVector(46.f, 30.f, 24.f), FVector(0.22f, 0.07f, 0.07f), Dark);   // mira
		AddPart(MCube, FVector(34.f, 30.f, -10.f), FVector(0.08f, 0.08f, 0.22f), Dark);  // cargador
		AddPart(MCyl, FVector(0, 0, BodyTop + 14.f), FVector(0.5f, 0.5f, 0.05f), FLinearColor::White, true); // visera
		break;
	default:
		AddPart(MSph, FVector(20.f, 44.f, 5.f), FVector(0.16f), Skin);                    // mano con baston
		AddPart(MCyl, FVector(20.f, 44.f, -5.f), FVector(0.07f, 0.07f, 1.6f), Wood);      // baston
		AddPart(MSph, FVector(20.f, 44.f, 78.f), FVector(0.3f), FLinearColor(0.2f, 1.f, 0.35f)); // orbe
		AddPart(MCyl, FVector(0, 0, BodyTop - 18.f), FVector(0.8f, 0.8f, 0.1f), FLinearColor::White, true); // cinturon/tunica de equipo
		break;
	}

	BarBack->SetRelativeScale3D(FVector(0.1f, 1.1f, 0.03f));
	BarBack->SetRelativeLocation(FVector(-30.f, 0, 125.f));
	BarFill->SetRelativeScale3D(FVector(0.12f, 1.0f, 0.04f));
	BarFill->SetRelativeLocation(FVector(-30.f, 0, 126.f));
	StunMark->SetRelativeScale3D(FVector(0.35f));
	StunMark->SetRelativeLocation(FVector(0, 0, 150.f));

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (UMaterialInterface* Toon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BattleSimulator/M_Toon.M_Toon"), nullptr, LOAD_NoWarn)) Base = Toon;
	auto MakeMID =[&](UStaticMeshComponent* C) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this); C->SetMaterial(0, M); return M; };
	BodyMID = MakeMID(Body);
	RingMID = MakeMID(RingOuter);
	RoleMID = MakeMID(RoleA);
	RoleB->SetMaterial(0, RoleMID);
	BarMID = MakeMID(BarFill);
	UMaterialInstanceDynamic* BackMID = MakeMID(BarBack);
	BackMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.02f));
	UMaterialInstanceDynamic* InnerMID = MakeMID(RingInner);
	InnerMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.03f, 0.03f, 0.03f));
	StunMID = MakeMID(StunMark);
	StunMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.9f, 0.1f));
	ApplyColors();
}

void ABattleUnit::ApplyColors()
{
	const FLinearColor TeamColor = Team == EBattleTeam::Blue ? FLinearColor(0.05f, 0.25f, 1.f) : FLinearColor(1.f, 0.08f, 0.05f);
	if (RingMID) RingMID->SetVectorParameterValue(TEXT("Color"), TeamColor);
	for (UMaterialInstanceDynamic* M : TeamPartMIDs) if (M) M->SetVectorParameterValue(TEXT("Color"), TeamColor);
	if (BodyMID) BodyMID->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(TeamColor, FLinearColor(0.55f, 0.55f, 0.55f), 0.15f));
	if (RoleMID) RoleMID->SetVectorParameterValue(TEXT("Color"), Archetype == EBattleArchetype::Healer ? FLinearColor(0.1f, 1.f, 0.2f) : FLinearColor(0.95f, 0.95f, 0.9f));
}

void ABattleUnit::UpdateHealthBar()
{
	if (!BarFill) return;
	const float N = GetHealthNormalized();
	BarFill->SetRelativeScale3D(FVector(0.12f, FMath::Max(0.001f, N) * 1.0f, 0.04f));
	BarFill->SetRelativeLocation(FVector(-30.f, -(1.f - N) * 50.f, 126.f));
	if (BarMID) BarMID->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FLinearColor(1.f, 0.1f, 0.05f), FLinearColor(0.15f, 1.f, 0.2f), N));
}

bool ABattleUnit::IsAlive() const { return !bDeadHandled && Health && !Health->IsDead(); }
float ABattleUnit::GetHealthNormalized() const { return Health ? Health->GetHealthNormalized() : 0.f; }

bool ABattleUnit::IsActionReady() const
{
	return GetWorld() && (GetWorld()->GetTimeSeconds() - LastActionTime) >= Stats.ActionInterval;
}

float ABattleUnit::EdgeDistanceTo(const AActor* Other) const
{
	if (!Other) return TNumericLimits<float>::Max();
	float R = 0.f;
	if (const ACharacter* C = Cast<ACharacter>(Other)) R = C->GetCapsuleComponent()->GetScaledCapsuleRadius();
	return FMath::Max(0.f, (float)FVector::Dist2D(GetActorLocation(), Other->GetActorLocation()) - GetCapsuleComponent()->GetScaledCapsuleRadius() - R);
}

bool ABattleUnit::HasWorldLineOfSight(const AActor* Other) const
{
	if (!Other || !GetWorld()) return false;
	FCollisionQueryParams P(SCENE_QUERY_STAT(BattleLOS), false, this);
	P.AddIgnoredActor(Other);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Other->GetActorLocation(), ECC_Visibility, P);
}

bool ABattleUnit::HasClearShot(const ABattleUnit* Target) const
{
	if (!Target || !GetWorld() || !HasWorldLineOfSight(Target)) return false;
	FCollisionQueryParams P(SCENE_QUERY_STAT(BattleShot), false, this);
	TArray<FHitResult> Hits;
	FCollisionObjectQueryParams Obj(ECC_Pawn);
	GetWorld()->LineTraceMultiByObjectType(Hits, GetActorLocation(), Target->GetActorLocation(), Obj, P);
	for (const FHitResult& H : Hits)
	{
		if (H.GetActor() == this) continue;
		return H.GetActor() == Target; // primer pawn en el camino: debe ser el objetivo
	}
	return true;
}

bool ABattleUnit::CanStrike(const ABattleUnit* Target, FString* Why) const
{
	auto Fail = [&](const TCHAR* S) { if (Why) *Why = S; return false; };
	if (!IsAlive() || IsStunned()) return Fail(TEXT("self"));
	if (!Target || !IsValid(Target) || !Target->IsAlive()) return Fail(TEXT("target invalid"));
	if (!IsEnemyOf(Target)) return Fail(TEXT("not enemy"));
	if (!IsActionReady()) return Fail(TEXT("cooldown"));
	if (EdgeDistanceTo(Target) > Stats.MaxRange) return Fail(TEXT("range"));
	if (!HasWorldLineOfSight(Target)) return Fail(TEXT("obstacle"));
	return true;
}

bool ABattleUnit::CanShoot(const ABattleUnit* Target, FString* Why) const
{
	auto Fail = [&](const TCHAR* S) { if (Why) *Why = S; return false; };
	if (!IsAlive() || IsStunned()) return Fail(TEXT("self"));
	if (!Target || !IsValid(Target) || !Target->IsAlive()) return Fail(TEXT("target invalid"));
	if (!IsEnemyOf(Target)) return Fail(TEXT("not enemy"));
	if (Ammo <= 0) return Fail(TEXT("no ammo"));
	if (!IsActionReady()) return Fail(TEXT("cooldown"));
	const float D = EdgeDistanceTo(Target);
	if (D > Stats.MaxRange) return Fail(TEXT("too far"));
	if (D < Stats.MinRange) return Fail(TEXT("too close"));
	if (!HasClearShot(Target)) return Fail(TEXT("blocked"));
	return true;
}

bool ABattleUnit::CanHeal(const ABattleUnit* Target, FString* Why) const
{
	auto Fail = [&](const TCHAR* S) { if (Why) *Why = S; return false; };
	if (!IsAlive() || IsStunned()) return Fail(TEXT("self"));
	if (!Target || Target == this || !IsValid(Target) || !Target->IsAlive()) return Fail(TEXT("target invalid"));
	if (Target->Team != Team) return Fail(TEXT("not ally"));
	if (Target->GetHealthNormalized() >= 0.999f) return Fail(TEXT("full health"));
	if (!IsActionReady()) return Fail(TEXT("cooldown"));
	if (EdgeDistanceTo(Target) > Stats.MaxRange) return Fail(TEXT("range"));
	if (!HasWorldLineOfSight(Target)) return Fail(TEXT("no sight"));
	return true;
}

bool ABattleUnit::ApplyStrike(ABattleUnit* Target)
{
	if (!CanStrike(Target)) return false;
	LastActionTime = GetWorld()->GetTimeSeconds();
	++FBattleTelemetry::Strikes;
	Target->TakeBattleDamage(Stats.ActionAmount, this);
	return true;
}

bool ABattleUnit::ApplyShot(ABattleUnit* Target)
{
	if (!CanShoot(Target)) return false;
	LastActionTime = GetWorld()->GetTimeSeconds();
	--Ammo;
	++FBattleTelemetry::Shots;
	DrawDebugLine(GetWorld(), GetActorLocation() + GetActorForwardVector() * 50.f, Target->GetActorLocation(), FColor::Yellow, false, 0.12f, 0, 4.f);
	Target->TakeBattleDamage(Stats.ActionAmount, this);
	return true;
}

bool ABattleUnit::ApplyHeal(ABattleUnit* Target)
{
	if (!CanHeal(Target)) return false;
	LastActionTime = GetWorld()->GetTimeSeconds();
	FBattleTelemetry::Healed += Target->Health->ApplyHeal(Stats.ActionAmount);
	++FBattleTelemetry::Heals;
	DrawDebugLine(GetWorld(), GetActorLocation() + FVector(0, 0, 60), Target->GetActorLocation() + FVector(0, 0, 60), FColor::Green, false, 0.35f, 0, 6.f);
	return true;
}

void ABattleUnit::FinishReload()
{
	Ammo = Stats.Magazine;
	++FBattleTelemetry::Reloads;
}

void ABattleUnit::SetTelegraph(bool bOn)
{
	if (RoleMID) RoleMID->SetVectorParameterValue(TEXT("Color"), bOn ? FLinearColor(1.f, 0.85f, 0.1f) :
		(Archetype == EBattleArchetype::Healer ? FLinearColor(0.1f, 1.f, 0.2f) : FLinearColor(0.95f, 0.95f, 0.9f)));
	if (Body) Body->SetRelativeScale3D(bOn ? BaseBodyScale * 1.15f : BaseBodyScale);
}

float ABattleUnit::TakeBattleDamage(float Amount, ABattleUnit* Source)
{
	if (!IsAlive()) return 0.f;
	const float Applied = Health->ApplyDamage(Amount);
	FBattleTelemetry::Damage += Applied;
	if (Applied <= 0.f || !IsAlive()) return Applied;
	if (ABattleAIController* C = GetBattleController()) C->NotifyDamaged(Source);
	++HitCounter;
	if (StunEveryNthHit > 0 && HitCounter % StunEveryNthHit == 0)
	{
		if (!bStunned) EnterStun(); // no reinicia el temporizador en curso
	}
	else if (BodyMID)
	{
		BodyMID->SetVectorParameterValue(TEXT("Color"), FLinearColor::White);
		GetWorldTimerManager().SetTimer(FlashTimer, this, &ABattleUnit::EndFlash, HitFlashDuration, false);
	}
	return Applied;
}

void ABattleUnit::EnterStun()
{
	bStunned = true;
	++FBattleTelemetry::Stuns;
	++InterruptEpoch;
	if (StunMark) StunMark->SetVisibility(true);
	if (ABattleAIController* C = GetBattleController()) C->StopMovement();
	GetWorldTimerManager().SetTimer(StunTimer, this, &ABattleUnit::EndStun, StunDuration, false);
}

void ABattleUnit::EndStun()
{
	bStunned = false;
	if (StunMark) StunMark->SetVisibility(false);
}

void ABattleUnit::EndFlash() { if (IsAlive()) ApplyColors(); }

void ABattleUnit::HandleHealthChanged(UBattleHealthComponent*) { UpdateHealthBar(); }

void ABattleUnit::HandleDied(UBattleHealthComponent*)
{
	if (bDeadHandled) return;
	bDeadHandled = true;
	++FBattleTelemetry::Deaths;
	++InterruptEpoch;
	ActionLabel = TEXT("Dead");
	GetWorldTimerManager().ClearTimer(StunTimer);
	GetWorldTimerManager().ClearTimer(FlashTimer);
	if (StunMark) StunMark->SetVisibility(false);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (ABattleAIController* C = GetBattleController()) C->HandleOwnerDied();
	if (BodyMID) BodyMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.02f));
	if (RingOuter) RingOuter->SetVisibility(false);
	for (UStaticMeshComponent* E : Extras) if (E) E->SetVisibility(false);
	if (BarFill) BarFill->SetVisibility(false);
	if (BarBack) BarBack->SetVisibility(false);
	if (ABattleManager* M = ABattleManager::Get(GetWorld())) M->UnregisterUnit(this);
	OnUnitDied.Broadcast(this);
	SetLifeSpan(DeathLingerTime);
}
