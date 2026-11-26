// Constructor de assets de Battle Simulator (solo editor). Uso: consola del editor "Battle.BuildAssets".
// Crea DataTables Markov, consultas EQS, los tres StateTrees y el mapa L_BattleSimulator.
#if WITH_EDITOR

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "Engine/DataTable.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryOption.h"
#include "Components/SkyLightComponent.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeState.h"
#include "StateTreeEditingSubsystem.h"
#include "StateTreeCompilerLog.h"
#include "StateTreeEditorModule.h"
#include "StateTreeEditorSchema.h"
#include "Components/StateTreeAIComponentSchema.h"
#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Components/LightComponent.h"
#include "GameFramework/WorldSettings.h"
#include "BattleSimulator/BattleTypes.h"
#include "BattleSimulator/BattleMarkov.h"
#include "BattleSimulator/BattleEQS.h"
#include "BattleSimulator/BattleManager.h"
#include "BattleSimulator/BattleGameMode.h"
#include "BattleSimulator/BattleStateTreeNodes.h"
#include "AI/StateTreeTask_MoveToEQSResult.h"

DEFINE_LOG_CATEGORY_STATIC(LogBattleBuild, Log, All);

namespace
{
	const FString GRoot = TEXT("/Game/BattleSimulator");

	template <typename T>
	T* CreateAndSave(const FString& Folder, const FString& Name, TFunctionRef<void(T*)> Init)
	{
		const FString PackagePath = GRoot / Folder / Name;
		UPackage* Package = CreatePackage(*PackagePath);
		T* Asset = NewObject<T>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
		Init(Asset);
		FAssetRegistryModule::AssetCreated(Asset);
		Package->MarkPackageDirty();
		const FString File = FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		if (!UPackage::SavePackage(Package, Asset, *File, Args))
		{
			UE_LOG(LogBattleBuild, Error, TEXT("No se pudo guardar %s"), *PackagePath);
		}
		else
		{
			UE_LOG(LogBattleBuild, Log, TEXT("Guardado %s"), *PackagePath);
		}
		return Asset;
	}

	UDataTable* BuildMarkov(EBattleArchetype A)
	{
		const FString Name = FString::Printf(TEXT("DT_Markov_%s"), BattleNames::ArchetypeName(A));
		return CreateAndSave<UDataTable>(TEXT("Data"), Name, [A](UDataTable* DT) {
			DT->RowStruct = FBattleMarkovRow::StaticStruct();
			for (int32 Row = 0; Row < 3; ++Row)
			{
				float W[3];
				FBattleMarkov::GetDefaultRow(A, Row, W);
				FBattleMarkovRow R; R.W0 = W[0]; R.W1 = W[1]; R.W2 = W[2];
				DT->AddRow(FName(BattleNames::TacticName(BattleNames::MarkovOption(A, Row))), R);
			}
		});
	}

	UEnvQuery* BuildEQS(const TCHAR* Name, int32 Kind)
	{
		return CreateAndSave<UEnvQuery>(TEXT("AI/EQS"), Name, [Name, Kind](UEnvQuery* Q) {
			UEnvQuery* Tmp = BattleEQSBuilder::BuildQuery(Q, NAME_None, Kind);
			Q->GetOptionsMutable() = Tmp->GetOptionsMutable();
			for (UEnvQueryOption* O : Q->GetOptionsMutable()) { if (O) O->Rename(nullptr, Q, REN_DontCreateRedirectors | REN_NonTransactional); }
		});
	}

	// ----- StateTree -----
	using FNodeCopy = FStateTreeEditorNode;

	struct FTreeBuilder
	{
		UStateTree* Tree = nullptr;
		UStateTreeEditorData* Ed = nullptr;
		FNodeCopy Eval;

		void Bind(const FNodeCopy& Src, const TCHAR* SrcPath, const FNodeCopy& Dst, const TCHAR* DstPath)
		{
			if (!Ed->AddPropertyBinding(Src, SrcPath, Dst, DstPath))
			{
				UE_LOG(LogBattleBuild, Warning, TEXT("Binding fallido %s -> %s"), SrcPath, DstPath);
			}
		}

		void FlagCond(FStateTreeTransition& T, const TCHAR* EvalProp, bool bExpected)
		{
			auto& C = T.AddCondition<FBattleFlagCondition>();
			C.GetInstanceData().bExpected = bExpected;
			Bind(Eval, EvalProp, C, TEXT("bValue"));
		}
		void FlagEnter(UStateTreeState& S, const TCHAR* EvalProp, bool bExpected)
		{
			auto& C = S.AddEnterCondition<FBattleFlagCondition>();
			C.GetInstanceData().bExpected = bExpected;
			Bind(Eval, EvalProp, C, TEXT("bValue"));
		}
		FStateTreeTransition& Goto(UStateTreeState& From, EStateTreeTransitionTrigger Trig, UStateTreeState& To)
		{
			return From.AddTransition(Trig, EStateTreeTransitionType::GotoState, &To);
		}

		UStateTreeState& ActionState(UStateTreeState& Parent, UStateTreeState& Decide, const TCHAR* Name, EBattleActionKind Kind, bool bBindEnemy, bool bBindAlly, float Timeout)
		{
			UStateTreeState& S = Parent.AddChildState(Name);
			auto& T = S.AddTask<FBattleActionTask>(); T.GetNode().Name = FName(Name);
			T.GetInstanceData().Kind = Kind;
			T.GetInstanceData().Timeout = Timeout;
			if (bBindEnemy) Bind(Eval, TEXT("TargetEnemy"), T, TEXT("TargetEnemy"));
			if (bBindAlly) Bind(Eval, TEXT("WoundedAlly"), T, TEXT("WoundedAlly"));
			Goto(S, EStateTreeTransitionTrigger::OnStateCompleted, Decide);
			return S;
		}

		UStateTreeState& QueryState(UStateTreeState& Parent, UStateTreeState& Decide, const TCHAR* Name, EBattleQueryKind Kind)
		{
			UStateTreeState& S = Parent.AddChildState(Name);
			auto& Q = S.AddTask<FBattleQueryTask>(); Q.GetNode().Name = FName(*FString::Printf(TEXT("%s EQS"), Name));
			Q.GetInstanceData().Kind = Kind;
			Q.GetInstanceData().Timeout = 3.f;
			FNodeCopy QCopy = Q;
			auto& M = S.AddTask<FStateTreeTask_MoveToEQSResult>(); M.GetNode().Name = FName(*FString::Printf(TEXT("%s Move"), Name));
			M.GetInstanceData().ResultWaitTimeout = 3.f;
			M.GetInstanceData().MoveTimeout = 8.f;
			M.GetInstanceData().AcceptanceRadius = 75.f;
			// Property Binding real: salida EQS -> entrada de movimiento.
			Bind(QCopy, TEXT("BestLocation"), M, TEXT("TargetLocation"));
			Bind(QCopy, TEXT("HasBestLocation"), M, TEXT("HasTargetLocation"));
			Goto(S, EStateTreeTransitionTrigger::OnStateCompleted, Decide);
			return S;
		}
	};

	UStateTree* BuildTree(EBattleArchetype A)
	{
		const FString Name = FString::Printf(TEXT("ST_%s"), BattleNames::ArchetypeName(A));
		return CreateAndSave<UStateTree>(TEXT("AI/StateTrees"), Name, [A](UStateTree* Tree) {
			FTreeBuilder B;
			B.Tree = Tree;
			TNonNullSubclassOf<UStateTreeEditorData> EdClass = FStateTreeEditorModule::GetModule().GetEditorDataClass(UStateTreeAIComponentSchema::StaticClass());
			UStateTreeEditorData* Ed = NewObject<UStateTreeEditorData>(Tree, EdClass, FName(), RF_Transactional);
			Tree->EditorData = Ed;
			Ed->Schema = NewObject<UStateTreeSchema>(Ed, UStateTreeAIComponentSchema::StaticClass(), FName(), RF_Transactional);
			B.Ed = Ed;

			// Evaluator global (contexto desacoplado por agente).
			auto& EvalNode = Ed->AddEvaluator<FBattleContextEvaluator>(); EvalNode.GetNode().Name = FName("BattleContext");
			B.Eval = EvalNode;

			UStateTreeState& Root = Ed->AddRootState();
			Root.Name = FName("Root");
			Root.Type = EStateTreeStateType::Group;

			UStateTreeState& Init = Root.AddChildState(TEXT("Initialize"));
			{ auto& W = Init.AddTask<FBattleWaitTask>(); W.GetNode().Name = FName("Init"); W.GetInstanceData().Duration = 0.1f; W.GetInstanceData().Label = TEXT("Initialize"); }
			UStateTreeState& Dead = Root.AddChildState(TEXT("Dead"));
			UStateTreeState& Stun = Root.AddChildState(TEXT("HitReact_Stun"));
			UStateTreeState& Alive = Root.AddChildState(TEXT("Alive"), EStateTreeStateType::Group);

			Root.Description = TEXT("Raiz. Evaluator global BattleContext publica el contexto del agente (equipo, objetivo, salud, municion, aliado herido...). Prioridad: Dead > Stun > Combat > Search > Patrol/Idle.");
			Init.Description = TEXT("Initialize: espera breve hasta que equipo/arquetipo/controlador esten listos; luego pasa a Alive.");
			Dead.Description = TEXT("Dead: prioridad absoluta. Detiene movimiento; la unidad se destruye tras ~0.4 s.");
			Stun.Description = TEXT("HitReact/Stun: cada 3er impacto aplica 0.35 s de Stun; interrumpe acciones y navegacion.");
			Alive.Description = TEXT("Alive: transiciones por Tick hacia Dead y Stun (maxima prioridad).");
			B.Goto(Init, EStateTreeTransitionTrigger::OnStateCompleted, Alive);

			B.FlagEnter(Dead, TEXT("IsDead"), true);
			{ auto& H = Dead.AddTask<FBattleHoldTask>(); H.GetNode().Name = FName("Dead"); H.GetInstanceData().Label = TEXT("Dead"); }

			B.FlagEnter(Stun, TEXT("IsStunned"), true);
			{ auto& H = Stun.AddTask<FBattleHoldTask>(); H.GetNode().Name = FName("Stun"); H.GetInstanceData().bFinishWhenNotStunned = true; H.GetInstanceData().Label = TEXT("Stun"); }
			B.FlagCond(B.Goto(Stun, EStateTreeTransitionTrigger::OnTick, Dead), TEXT("IsDead"), true);
			B.Goto(Stun, EStateTreeTransitionTrigger::OnStateCompleted, Alive);

			// Prioridades: Dead > Stun > resto, evaluadas cada tick desde Alive.
			B.FlagCond(B.Goto(Alive, EStateTreeTransitionTrigger::OnTick, Dead), TEXT("IsDead"), true);
			B.FlagCond(B.Goto(Alive, EStateTreeTransitionTrigger::OnTick, Stun), TEXT("IsStunned"), true);

			UStateTreeState& Combat = Alive.AddChildState(TEXT("Combat"), EStateTreeStateType::Group);
			UStateTreeState& Search = Alive.AddChildState(TEXT("Search"));
			UStateTreeState& Patrol = Alive.AddChildState(TEXT("Patrol"));
			UStateTreeState& Idle = Alive.AddChildState(TEXT("Idle"));

			B.FlagEnter(Combat, TEXT("InCombat"), true);
			B.FlagCond(B.Goto(Combat, EStateTreeTransitionTrigger::OnTick, Alive), TEXT("InCombat"), false);

			// --- Combate: Decide + tacticas ---
			Combat.Description = TEXT("Combate: se entra con InCombat (enemigo percibido, o aliado herido para el healer). Ciclo: Decide (Markov) -> tactica -> Decide.");
			Search.Description = TEXT("Search: busca la ultima posicion conocida durante maximo 5 s (memoria acotada).");
			Patrol.Description = TEXT("Patrol: camina a puntos transitables del centro/mitad rival (no usa posiciones enemigas).");
			Idle.Description = TEXT("Idle: reposo breve aleatorio entre patrullas.");
			UStateTreeState& Decide = Combat.AddChildState(TEXT("Decide"));
			Decide.Description = TEXT("Decide: lee la fila Markov del ultimo estado tactico, aplica modificadores (salud <30%), descarta acciones imposibles (precondiciones), normaliza y muestrea UNA vez. Publica NextTacticalState.");
			auto& DecideTask = Decide.AddTask<FBattleDecideTask>(); DecideTask.GetNode().Name = FName("Decide (Markov)");
			FNodeCopy DecideCopy = DecideTask;
			B.Bind(B.Eval, TEXT("TargetEnemy"), DecideTask, TEXT("TargetEnemy"));
			B.Bind(B.Eval, TEXT("HasTarget"), DecideTask, TEXT("HasTarget"));
			B.Bind(B.Eval, TEXT("WoundedAlly"), DecideTask, TEXT("WoundedAlly"));
			B.Bind(B.Eval, TEXT("AllyHealthNormalized"), DecideTask, TEXT("AllyHealthNormalized"));
			B.Bind(B.Eval, TEXT("HealthNormalized"), DecideTask, TEXT("HealthNormalized"));
			B.Bind(B.Eval, TEXT("IsCriticalHealth"), DecideTask, TEXT("IsCriticalHealth"));
			B.Bind(B.Eval, TEXT("Ammo"), DecideTask, TEXT("Ammo"));

			auto TacticTransition = [&](UStateTreeState& Target, EBattleTactic Tactic) {
				FStateTreeTransition& T = B.Goto(Decide, EStateTreeTransitionTrigger::OnStateCompleted, Target);
				auto& C = T.AddCondition<FBattleTacticCondition>();
				C.GetInstanceData().Expected = Tactic;
				B.Bind(DecideCopy, TEXT("NextTacticalState"), C, TEXT("Value"));
			};

			UStateTreeState& Wait = Combat.AddChildState(TEXT("Fallback_Wait"));
			{ auto& W = Wait.AddTask<FBattleWaitTask>(); W.GetNode().Name = FName("Fallback"); W.GetInstanceData().Duration = 1.f; W.GetInstanceData().Label = TEXT("FallbackWait"); }
			B.Goto(Wait, EStateTreeTransitionTrigger::OnStateCompleted, Decide);

			if (A == EBattleArchetype::Melee)
			{
				TacticTransition(B.ActionState(Combat, Decide, TEXT("Attack"), EBattleActionKind::Attack, true, false, 6.f), EBattleTactic::Attack);
				TacticTransition(B.QueryState(Combat, Decide, TEXT("Flank"), EBattleQueryKind::Flank), EBattleTactic::Flank);
				TacticTransition(B.QueryState(Combat, Decide, TEXT("Retreat"), EBattleQueryKind::Retreat), EBattleTactic::Retreat);
				TacticTransition(B.ActionState(Combat, Decide, TEXT("Pursue"), EBattleActionKind::Pursue, true, false, 4.f), EBattleTactic::Pursue);
			}
			else if (A == EBattleArchetype::Ranged)
			{
				TacticTransition(B.ActionState(Combat, Decide, TEXT("Shoot"), EBattleActionKind::Shoot, true, false, 2.f), EBattleTactic::Shoot);
				TacticTransition(B.QueryState(Combat, Decide, TEXT("Flank"), EBattleQueryKind::Flank), EBattleTactic::Flank);
				TacticTransition(B.QueryState(Combat, Decide, TEXT("Cover"), EBattleQueryKind::Cover), EBattleTactic::Cover);
				TacticTransition(B.ActionState(Combat, Decide, TEXT("Reload"), EBattleActionKind::Reload, false, false, 6.f), EBattleTactic::Reload);
				TacticTransition(B.ActionState(Combat, Decide, TEXT("Pursue"), EBattleActionKind::Pursue, true, false, 4.f), EBattleTactic::Pursue);
			}
			else
			{
				TacticTransition(B.ActionState(Combat, Decide, TEXT("Heal"), EBattleActionKind::Heal, false, true, 8.f), EBattleTactic::Heal);
				TacticTransition(B.ActionState(Combat, Decide, TEXT("Escort"), EBattleActionKind::Escort, false, false, 4.f), EBattleTactic::Escort);
				TacticTransition(B.QueryState(Combat, Decide, TEXT("Retreat"), EBattleQueryKind::Retreat), EBattleTactic::Retreat);
			}
			TacticTransition(Wait, EBattleTactic::None);

			// --- Busqueda, patrulla, reposo ---
			B.FlagEnter(Search, TEXT("HasLastKnown"), true);
			{ auto& P = Search.AddTask<FBattlePatrolTask>(); P.GetNode().Name = FName("SearchLastKnown"); P.GetInstanceData().bSearchLastKnown = true; P.GetInstanceData().Timeout = 8.f; }
			B.FlagCond(B.Goto(Search, EStateTreeTransitionTrigger::OnTick, Combat), TEXT("InCombat"), true);
			B.Goto(Search, EStateTreeTransitionTrigger::OnStateCompleted, Alive);

			{ auto& P = Patrol.AddTask<FBattlePatrolTask>(); P.GetNode().Name = FName("Patrol"); P.GetInstanceData().bSearchLastKnown = false; }
			B.FlagCond(B.Goto(Patrol, EStateTreeTransitionTrigger::OnTick, Combat), TEXT("InCombat"), true);
			B.Goto(Patrol, EStateTreeTransitionTrigger::OnStateCompleted, Idle);

			{ auto& W = Idle.AddTask<FBattleWaitTask>(); W.GetNode().Name = FName("Idle"); W.GetInstanceData().Duration = 1.5f; W.GetInstanceData().RandomDeviation = 1.f; W.GetInstanceData().Label = TEXT("Idle"); }
			B.FlagCond(B.Goto(Idle, EStateTreeTransitionTrigger::OnTick, Combat), TEXT("InCombat"), true);
			B.Goto(Idle, EStateTreeTransitionTrigger::OnStateCompleted, Patrol);

			FStateTreeCompilerLog Log;
			const bool bOk = UStateTreeEditingSubsystem::CompileStateTree(Tree, Log);
			UE_LOG(LogBattleBuild, Log, TEXT("Compilacion %s: %s"), *Tree->GetName(), bOk ? TEXT("OK") : TEXT("FALLO"));
			Log.DumpToLog(LogBattleBuild);
		});
	}

	void BuildMap(UDataTable* DM[3], UStateTree* ST[3], UEnvQuery* EQ[3])
	{
		UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
		if (!World) { UE_LOG(LogBattleBuild, Error, TEXT("No se pudo crear el mapa")); return; }

		World->GetWorldSettings()->DefaultGameMode = ABattleGameMode::StaticClass();

		ABattleManager* M = World->SpawnActor<ABattleManager>(FVector::ZeroVector, FRotator::ZeroRotator);
		M->SetActorLabel(TEXT("BattleManager"));
		M->MarkPackageDirty();
		M->MeleeTree = ST[0]; M->RangedTree = ST[1]; M->HealerTree = ST[2];
		M->MarkovMelee = DM[0]; M->MarkovRanged = DM[1]; M->MarkovHealer = DM[2];
		M->FlankQuery = EQ[0]; M->CoverQuery = EQ[1]; M->RetreatQuery = EQ[2];

		ANavMeshBoundsVolume* Vol = World->SpawnActor<ANavMeshBoundsVolume>(FVector(0, 0, 150), FRotator::ZeroRotator);
		UCubeBuilder* Cube = NewObject<UCubeBuilder>();
		Cube->X = 3900.f; Cube->Y = 5400.f; Cube->Z = 700.f;
		UActorFactory::CreateBrushForVolumeActor(Vol, Cube);

		ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 1000), FRotator(-55.f, 20.f, 0.f));
		Sun->GetLightComponent()->SetIntensity(2.2f);
		ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 800), FRotator::ZeroRotator);
		Sky->GetLightComponent()->SetIntensity(1.f);

		// Navegacion: generacion dinamica en runtime y construccion en el editor.
		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			Nav->Build();
		}
		for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
		{
			if (FProperty* P = It->GetClass()->FindPropertyByName(TEXT("RuntimeGeneration")))
			{
				*P->ContainerPtrToValuePtr<uint8>(*It) = (uint8)ERuntimeGenerationType::Dynamic;
			}
		}

		const bool bSaved = UEditorLoadingAndSavingUtils::SaveMap(World, GRoot / TEXT("Maps/L_BattleSimulator"));
		UE_LOG(LogBattleBuild, Log, TEXT("Mapa L_BattleSimulator guardado: %s"), bSaved ? TEXT("OK") : TEXT("FALLO"));
	}

	void BuildAll(const TArray<FString>&)
	{
		UE_LOG(LogBattleBuild, Log, TEXT("=== Battle.BuildAssets ==="));
		UDataTable* DM[3] = { BuildMarkov(EBattleArchetype::Melee), BuildMarkov(EBattleArchetype::Ranged), BuildMarkov(EBattleArchetype::Healer) };
		UEnvQuery* EQ[3] = { BuildEQS(TEXT("EQS_Flank"), 0), BuildEQS(TEXT("EQS_Cover"), 1), BuildEQS(TEXT("EQS_Retreat"), 2) };
		UStateTree* ST[3] = { BuildTree(EBattleArchetype::Melee), BuildTree(EBattleArchetype::Ranged), BuildTree(EBattleArchetype::Healer) };
		BuildMap(DM, ST, EQ);
		UE_LOG(LogBattleBuild, Log, TEXT("=== Battle.BuildAssets terminado ==="));
	}

	// Material toon (cel shading) sin luces: 3 bandas segun la direccion del sol + borde oscuro tipo contorno.
	void BuildToon(const TArray<FString>&)
	{
		CreateAndSave<UMaterial>(TEXT(""), TEXT("M_Toon"), [](UMaterial* M)
		{
			M->SetShadingModel(MSM_Unlit);
			UMaterialEditorOnlyData* Ed = M->GetEditorOnlyData();
			auto* Col = NewObject<UMaterialExpressionVectorParameter>(M);
			Col->ParameterName = TEXT("Color");
			Col->DefaultValue = FLinearColor(0.5f, 0.5f, 0.5f, 1.f);
			auto* Nrm = NewObject<UMaterialExpressionPixelNormalWS>(M);
			auto* Cam = NewObject<UMaterialExpressionCameraVectorWS>(M);
			auto* Cus = NewObject<UMaterialExpressionCustom>(M);
			Cus->OutputType = CMOT_Float3;
			Cus->Description = TEXT("Toon: bandas + contorno");
			Cus->Code = TEXT(
				"float3 n = normalize(N); float3 v = normalize(V);\n"
				"float nl = dot(n, normalize(float3(0.45, -0.3, 0.85)));\n"
				"float band = nl > 0.55 ? 1.15 : (nl > 0.05 ? 0.75 : 0.42);\n"
				"float rim = saturate(dot(n, v));\n"
				"return rim < 0.3 ? C.rgb * 0.08 : C.rgb * band;");
			Cus->Inputs.Empty();
			FCustomInput I0; I0.InputName = TEXT("C"); I0.Input.Connect(0, Col); Cus->Inputs.Add(I0);
			FCustomInput I1; I1.InputName = TEXT("N"); I1.Input.Connect(0, Nrm); Cus->Inputs.Add(I1);
			FCustomInput I2; I2.InputName = TEXT("V"); I2.Input.Connect(0, Cam); Cus->Inputs.Add(I2);
			M->GetExpressionCollection().AddExpression(Col);
			M->GetExpressionCollection().AddExpression(Nrm);
			M->GetExpressionCollection().AddExpression(Cam);
			M->GetExpressionCollection().AddExpression(Cus);
			Ed->EmissiveColor.Connect(0, Cus);
			M->PostEditChange();
		});
	}

	FAutoConsoleCommand GBuildToonCmd(TEXT("Battle.BuildToon"), TEXT("Crea /Game/BattleSimulator/M_Toon"),
		FConsoleCommandWithArgsDelegate::CreateStatic(&BuildToon));

	FAutoConsoleCommand GBuildAssetsCmd(TEXT("Battle.BuildAssets"),
		TEXT("Crea DataTables Markov, EQS, StateTrees y el mapa L_BattleSimulator en /Game/BattleSimulator"),
		FConsoleCommandWithArgsDelegate::CreateStatic(&BuildAll));
}

#endif // WITH_EDITOR
