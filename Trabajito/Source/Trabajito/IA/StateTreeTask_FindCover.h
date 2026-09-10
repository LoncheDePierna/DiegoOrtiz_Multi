// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

#include "StateTreeTaskBase.h"
#include "EnvironmentQuery/EnvQueryTypes.h"

class AAIController;
class UEnvQuery;

/*
UStruct()
struct StateTreeTask_FindCoverInstanceData 
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;
	
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<UEnvQuery> CoverQuery = nullptr;
	
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TEnumAsByte<EEnvQueryRunMode::Type> RunMode = EEnvQueryRunMode::SingleResult; 
};
*/
class TRABAJITO_API StateTreeTask_FindCover
{
public:
	StateTreeTask_FindCover();
	~StateTreeTask_FindCover();
};
