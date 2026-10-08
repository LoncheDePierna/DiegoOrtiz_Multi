#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "CustomAIController.generated.h"

class UStateTreeAIComponent;

UCLASS()
class PROYECTO_API ACustomAIController : public AAIController
{
	GENERATED_BODY()
public:
	ACustomAIController();
	
	UFUNCTION(BlueprintCallable, Category = "AI")
	void RequestCover();

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;
};
