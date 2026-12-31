#include "TTArt.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "TTMapLogic.h"
#include "TimeTorch.h"

namespace
{
	template <typename T>
	T* LoadArt(const TCHAR* Folder, const TCHAR* Name)
	{
		const FString Package = FString::Printf(TEXT("/Game/TT/%s/%s"), Folder, Name);
		if (T* Loaded = FindObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name)))
		{
			return Loaded;
		}
		if (!FPackageName::DoesPackageExist(Package))
		{
			static TSet<FString> Reported;
			if (!Reported.Contains(Package))
			{
				Reported.Add(Package);
				UE_LOG(LogTimeTorch, Warning, TEXT("Art: %s is missing. Run Scripts\\make_assets.ps1; basic shapes are used until then."), *Package);
			}
			return nullptr;
		}
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name));
	}
}

UStaticMesh* TTArt::Mesh(const TCHAR* Name, const TCHAR* Fallback)
{
	if (UStaticMesh* M = LoadArt<UStaticMesh>(TEXT("Meshes"), Name))
	{
		return M;
	}
	return LoadObject<UStaticMesh>(nullptr, Fallback);
}

UStaticMesh* TTArt::HouseMesh(const TCHAR* Name)
{
	if (TTMap::InSpace(TTMap::Chosen()))
	{
		const FString Own = FString(TEXT("SM_Base_")) + (Name + 3); // without its SM_
		if (FPackageName::DoesPackageExist(TEXT("/Game/TT/Meshes/") + Own))
		{
			return Mesh(*Own);
		}
	}
	return Mesh(Name);
}

UMaterialInterface* TTArt::Material(const TCHAR* Name)
{
	if (UMaterialInterface* M = LoadArt<UMaterialInterface>(TEXT("Materials"), Name))
	{
		return M;
	}
	return LoadObject<UMaterialInterface>(nullptr, TT::BaseMaterialPath());
}

UTexture2D* TTArt::Picture(const TCHAR* Name)
{
	return LoadArt<UTexture2D>(TEXT("Materials"), Name);
}

bool TTArt::IsAvailable()
{
	return LoadArt<UMaterialInterface>(TEXT("Materials"), TEXT("M_Solid")) != nullptr;
}

UMaterialInstanceDynamic* TTArt::Make(UObject* Outer, const TCHAR* Name, const FLinearColor& Color, const FFinish& Finish)
{
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Material(Name), Outer);
	MID->SetVectorParameterValue(TT::ColorParam(), Color);
	const TPair<FName, float> Values[] = {
		{TEXT("Roughness"), Finish.Roughness}, {TEXT("Metallic"), Finish.Metallic}, {TEXT("Emissive"), Finish.Emissive}, {TEXT("Variation"), Finish.Variation}};
	for (const TPair<FName, float>& V : Values)
	{
		if (V.Value >= 0.f)
		{
			MID->SetScalarParameterValue(V.Key, V.Value);
		}
	}
	return MID;
}

UInstancedStaticMeshComponent* TTArt::Layer(AActor* Owner, const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Material, bool bCollision)
{
	UInstancedStaticMeshComponent* Layer = NewObject<UInstancedStaticMeshComponent>(Owner, FName(Name));
	Layer->SetMobility(EComponentMobility::Movable);
	Layer->SetStaticMesh(Mesh);
	Layer->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	Layer->SetCanEverAffectNavigation(false);
	Layer->SetupAttachment(Owner->GetRootComponent());
	if (Material)
	{
		for (int32 Slot = 0; Slot < FMath::Max(1, Layer->GetNumMaterials()); ++Slot)
		{
			Layer->SetMaterial(Slot, Material);
		}
	}
	Layer->RegisterComponent();
	Owner->AddInstanceComponent(Layer);
	return Layer;
}

UMaterialInstanceDynamic* TTArt::Tint(UPrimitiveComponent* Target, int32 Slot, const FLinearColor& Color)
{
	UMaterialInterface* Current = Target ? Target->GetMaterial(Slot) : nullptr;
	if (!Current)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = Target->CreateDynamicMaterialInstance(Slot, Current);
	MID->SetVectorParameterValue(TT::ColorParam(), Color);
	return MID;
}
