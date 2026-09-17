// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/StateTreeTask_FindCover.h"
#include "StateTreeExecutionContext.h"
#include "Components/StateTreeComponent.h"
#include "AIController.h"
#include "EnvironmentQuery/EnvQueryManager.h"

EStateTreeRunStatus FStateTreeTask_FindCover::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    // 1. Obtener la memoria de variables mutable asignada a este agente en particular.
    FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);

    // 2. Establecer el estado inicial en Running mientras el EQS procesa en segundo plano.
    InstanceData.ExecutionStatus = EStateTreeRunStatus::Running;

    // 3. Obtener y almacenar la referencia al AIController desde el contexto raíz.
    InstanceData.AIController = Cast<AAIController>(Context.GetOwner());

    // 4. Control de fallos preliminar: validar que exista asset de EQS y un AIController válido.
    if (!InstanceData.CoverQuery || !InstanceData.AIController)
    {
       return EStateTreeRunStatus::Failed;
    }

    // 5. Validar que el AIController esté poseyendo un Pawn (necesario para ubicar el centro de búsqueda).
    APawn* ControlledPawn = InstanceData.AIController->GetPawn();
    if (!ControlledPawn)
    {
       return EStateTreeRunStatus::Failed;
    }

    // 6. Configurar la petición al EQS pasando el asset y el Pawn que actúa como centro ("Querier").
    FEnvQueryRequest QueryRequest(InstanceData.CoverQuery, ControlledPawn);

    // 7. Generar un puntero débil al AIController para seguridad en la Lambda asíncrona.
    TWeakObjectPtr<AAIController> WeakController = InstanceData.AIController;

    // Guardamos una referencia débil a la tarea actual o usamos un enfoque directo sobre el controlador.
    // Nota: Como alternativa robusta, delegamos la escritura de datos al controlador o actualizamos 
    // la instancia de forma segura mediante un método del controlador si este implementa la lógica,
    // o bien aseguramos el acceso por medio de referencias válidas del componente.
    InstanceData.QueryRequestId = QueryRequest.Execute(
       InstanceData.RunMode,
       FQueryFinishedSignature::CreateLambda([WeakController](TSharedPtr<FEnvQueryResult> Result)
       {
          // Validar si el AIController sigue existiendo y no fue destruido durante la consulta.
          if (AAIController* Controller = WeakController.Get())
          {
             if (UStateTreeComponent* STComp = Controller->FindComponentByClass<UStateTreeComponent>())
             {
                if (Result.IsValid() && Result->IsSuccessful())
                {
                   FVector FoundLocation = Result->GetItemAsLocation(0);
                }
             }
          }
       })
    );

    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStateTreeTask_FindCover::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
    const FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
    return InstanceData.ExecutionStatus;
}