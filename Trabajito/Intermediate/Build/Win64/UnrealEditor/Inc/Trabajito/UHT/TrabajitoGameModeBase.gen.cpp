// Copyright Epic Games, Inc. All Rights Reserved.
/*===========================================================================
	Generated code exported from UnrealHeaderTool.
	DO NOT modify this manually! Edit the corresponding .h files instead!
===========================================================================*/

#include "UObject/GeneratedCppIncludes.h"
#include "Trabajito/TrabajitoGameModeBase.h"

PRAGMA_DISABLE_DEPRECATION_WARNINGS
static_assert(!UE_WITH_CONSTINIT_UOBJECT, "This generated code can only be compiled with !UE_WITH_CONSTINIT_OBJECT");
void EmptyLinkFunctionForGeneratedCodeTrabajitoGameModeBase() {}

// ********** Begin Cross Module References ********************************************************
ENGINE_API UClass* Z_Construct_UClass_AGameModeBase();
TRABAJITO_API UClass* Z_Construct_UClass_ATrabajitoGameModeBase();
TRABAJITO_API UClass* Z_Construct_UClass_ATrabajitoGameModeBase_NoRegister();
UPackage* Z_Construct_UPackage__Script_Trabajito();
// ********** End Cross Module References **********************************************************

// ********** Begin Class ATrabajitoGameModeBase ***************************************************
FClassRegistrationInfo Z_Registration_Info_UClass_ATrabajitoGameModeBase;
UClass* ATrabajitoGameModeBase::GetPrivateStaticClass()
{
	using TClass = ATrabajitoGameModeBase;
	if (!Z_Registration_Info_UClass_ATrabajitoGameModeBase.InnerSingleton)
	{
		GetPrivateStaticClassBody(
			TClass::StaticPackage(),
			TEXT("TrabajitoGameModeBase"),
			Z_Registration_Info_UClass_ATrabajitoGameModeBase.InnerSingleton,
			StaticRegisterNativesATrabajitoGameModeBase,
			sizeof(TClass),
			alignof(TClass),
			TClass::StaticClassFlags,
			TClass::StaticClassCastFlags(),
			TClass::StaticConfigName(),
			(UClass::ClassConstructorType)InternalConstructor<TClass>,
			(UClass::ClassVTableHelperCtorCallerType)InternalVTableHelperCtorCaller<TClass>,
			UOBJECT_CPPCLASS_STATICFUNCTIONS_FORCLASS(TClass),
			&TClass::Super::StaticClass,
			&TClass::WithinClass::StaticClass
		);
	}
	return Z_Registration_Info_UClass_ATrabajitoGameModeBase.InnerSingleton;
}
UClass* Z_Construct_UClass_ATrabajitoGameModeBase_NoRegister()
{
	return ATrabajitoGameModeBase::GetPrivateStaticClass();
}
struct Z_Construct_UClass_ATrabajitoGameModeBase_Statics
{
#if WITH_METADATA
	static constexpr UECodeGen_Private::FMetaDataPairParam Class_MetaDataParams[] = {
#if !UE_BUILD_SHIPPING
		{ "Comment", "/**\n * \n */" },
#endif
		{ "HideCategories", "Info Rendering MovementReplication Replication Actor Input Movement Collision Rendering HLOD WorldPartition DataLayers Transformation" },
		{ "IncludePath", "TrabajitoGameModeBase.h" },
		{ "ModuleRelativePath", "TrabajitoGameModeBase.h" },
		{ "ShowCategories", "Input|MouseInput Input|TouchInput" },
	};
#endif // WITH_METADATA

// ********** Begin Class ATrabajitoGameModeBase constinit property declarations *******************
// ********** End Class ATrabajitoGameModeBase constinit property declarations *********************
	static UObject* (*const DependentSingletons[])();
	static constexpr FCppClassTypeInfoStatic StaticCppClassTypeInfo = {
		TCppClassTypeTraits<ATrabajitoGameModeBase>::IsAbstract,
	};
	static const UECodeGen_Private::FClassParams ClassParams;
}; // struct Z_Construct_UClass_ATrabajitoGameModeBase_Statics
UObject* (*const Z_Construct_UClass_ATrabajitoGameModeBase_Statics::DependentSingletons[])() = {
	(UObject* (*)())Z_Construct_UClass_AGameModeBase,
	(UObject* (*)())Z_Construct_UPackage__Script_Trabajito,
};
static_assert(UE_ARRAY_COUNT(Z_Construct_UClass_ATrabajitoGameModeBase_Statics::DependentSingletons) < 16);
const UECodeGen_Private::FClassParams Z_Construct_UClass_ATrabajitoGameModeBase_Statics::ClassParams = {
	&ATrabajitoGameModeBase::StaticClass,
	"Game",
	&StaticCppClassTypeInfo,
	DependentSingletons,
	nullptr,
	nullptr,
	nullptr,
	UE_ARRAY_COUNT(DependentSingletons),
	0,
	0,
	0,
	0x009002ACu,
	METADATA_PARAMS(UE_ARRAY_COUNT(Z_Construct_UClass_ATrabajitoGameModeBase_Statics::Class_MetaDataParams), Z_Construct_UClass_ATrabajitoGameModeBase_Statics::Class_MetaDataParams)
};
void ATrabajitoGameModeBase::StaticRegisterNativesATrabajitoGameModeBase()
{
}
UClass* Z_Construct_UClass_ATrabajitoGameModeBase()
{
	if (!Z_Registration_Info_UClass_ATrabajitoGameModeBase.OuterSingleton)
	{
		UECodeGen_Private::ConstructUClass(Z_Registration_Info_UClass_ATrabajitoGameModeBase.OuterSingleton, Z_Construct_UClass_ATrabajitoGameModeBase_Statics::ClassParams);
	}
	return Z_Registration_Info_UClass_ATrabajitoGameModeBase.OuterSingleton;
}
ATrabajitoGameModeBase::ATrabajitoGameModeBase(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {}
DEFINE_VTABLE_PTR_HELPER_CTOR_NS(, ATrabajitoGameModeBase);
ATrabajitoGameModeBase::~ATrabajitoGameModeBase() {}
// ********** End Class ATrabajitoGameModeBase *****************************************************

// ********** Begin Registration *******************************************************************
struct Z_CompiledInDeferFile_FID_Documents_GitHub_MutlijudadorUwu_Trabajito_Source_Trabajito_TrabajitoGameModeBase_h__Script_Trabajito_Statics
{
	static constexpr FClassRegisterCompiledInInfo ClassInfo[] = {
		{ Z_Construct_UClass_ATrabajitoGameModeBase, ATrabajitoGameModeBase::StaticClass, TEXT("ATrabajitoGameModeBase"), &Z_Registration_Info_UClass_ATrabajitoGameModeBase, CONSTRUCT_RELOAD_VERSION_INFO(FClassReloadVersionInfo, sizeof(ATrabajitoGameModeBase), 3916358379U) },
	};
}; // Z_CompiledInDeferFile_FID_Documents_GitHub_MutlijudadorUwu_Trabajito_Source_Trabajito_TrabajitoGameModeBase_h__Script_Trabajito_Statics 
static FRegisterCompiledInInfo Z_CompiledInDeferFile_FID_Documents_GitHub_MutlijudadorUwu_Trabajito_Source_Trabajito_TrabajitoGameModeBase_h__Script_Trabajito_1125446555{
	TEXT("/Script/Trabajito"),
	Z_CompiledInDeferFile_FID_Documents_GitHub_MutlijudadorUwu_Trabajito_Source_Trabajito_TrabajitoGameModeBase_h__Script_Trabajito_Statics::ClassInfo, UE_ARRAY_COUNT(Z_CompiledInDeferFile_FID_Documents_GitHub_MutlijudadorUwu_Trabajito_Source_Trabajito_TrabajitoGameModeBase_h__Script_Trabajito_Statics::ClassInfo),
	nullptr, 0,
	nullptr, 0,
};
// ********** End Registration *********************************************************************

PRAGMA_ENABLE_DEPRECATION_WARNINGS
