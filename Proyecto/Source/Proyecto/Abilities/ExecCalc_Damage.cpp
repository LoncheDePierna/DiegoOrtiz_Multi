// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/ExecCalc_Damage.h"
#include "Online/UOnlineAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Curves/BezierUtilities.h"

struct FDamageStatics
{
	DECLARE_ATTRIBUTE_CAPTUREDEF(Armor);
	DECLARE_ATTRIBUTE_CAPTUREDEF(Health);
	FDamageStatics()
	{
		// Capture the Armor attribute from the source (the attacker)
		DEFINE_ATTRIBUTE_CAPTUREDEF(UUOnlineAttributeSet, Armor, Target, true);
		
		// Capture the Health attribute from the target (the one receiving damage)
		DEFINE_ATTRIBUTE_CAPTUREDEF(UUOnlineAttributeSet, Health, Target, false);
	}
};

static const FDamageStatics& DamageStatics()
{
	static FDamageStatics DStatics;
	return DStatics;
}

UExecCalc_Damage::UExecCalc_Damage()
{
	// This execution calculation requires the Armor and Health attributes to be captured
	RelevantAttributesToCapture.Add(DamageStatics().ArmorDef);
	RelevantAttributesToCapture.Add(DamageStatics().HealthDef);
}

void UExecCalc_Damage::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
	
	AActor* Source = SourceASC ? SourceASC->GetAvatarActor_Direct() : nullptr;
	AActor* Target = TargetASC ? TargetASC->GetAvatarActor_Direct() : nullptr;
	
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();
	
	const FGameplayTagContainer* SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	const FGameplayTagContainer* TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();
	
	FAggregatorEvaluateParameters EvaluationParameters;
	
	EvaluationParameters.SourceTags = SourceTags;
	EvaluationParameters.TargetTags = TargetTags;
	
	float Armor = 0.0f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		DamageStatics().ArmorDef, 
		EvaluationParameters, 
		Armor);
	
	Armor = FMath::Max(Armor, 0.0f);
	
	float BaseDamage = Spec.GetSetByCallerMagnitude(FGameplayTag::RequestGameplayTag(FName("Data.Damage")), false, 0.0f);
	
	float ArmorMitigation = 100.f / (100.f + Armor);
	float FinalDamage = BaseDamage * ArmorMitigation;
	
	if (TargetTags && TargetTags->HasTag(FGameplayTag::RequestGameplayTag(FName("State.Buff.Shield"))))
	{
		FinalDamage *= 0.5f;
	}
	if (FinalDamage > 0.0f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(DamageStatics().HealthProperty, EGameplayModOp::Additive, -FinalDamage));
	}
	
}
