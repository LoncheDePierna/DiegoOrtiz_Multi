// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "IAimSource.generated.h"

/**
 * 
 */

UINTERFACE(MinimalAPI)
class UAimSource : public UInterface
{
	GENERATED_BODY()
};

class PROYECTO_API IAimSource
{
	GENERATED_BODY()
	
public:
	IAimSource();

	virtual FVector GetAimOrigin() const = 0;
	
	virtual FVector GetAimDirection() const = 0;
};
