// Access to the generated art in /Game/TT (Scripts/art) and the engine template art copied by Scripts/make_assets.ps1.
#pragma once

#include "CoreMinimal.h"
#include "TTShared.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
class UStaticMesh;
class UTexture2D;

namespace TTArt
{
	/** /Game/TT/Meshes/<Name>; an engine basic shape when the art has not been generated. */
	UStaticMesh* Mesh(const TCHAR* Name, const TCHAR* Fallback = TT::CubePath());
	/** What stands in, on and at a house: on the Moon and on Mars SM_Base_* in the place of SM_* (Scripts/art/meshes.py, bases), if there is such a shape. */
	UStaticMesh* HouseMesh(const TCHAR* Name);
	/** /Game/TT/Materials/<Name>; BasicShapeMaterial when the art has not been generated. */
	UMaterialInterface* Material(const TCHAR* Name);

	/** /Game/TT/Materials/<Name>, a picture for the HUD; null when the art has not been generated. */
	UTexture2D* Picture(const TCHAR* Name);

	/** Surface values for M_Solid and its relatives; negative = keep the material's default. */
	struct FFinish
	{
		float Roughness = -1.f;
		float Metallic = -1.f;
		float Emissive = -1.f;
		float Variation = -1.f;
	};
	UMaterialInstanceDynamic* Make(UObject* Outer, const TCHAR* Name, const FLinearColor& Color, const FFinish& Finish = FFinish());

	/** Registers an instanced layer on an actor. Pass a null material to keep the mesh's own materials. */
	UInstancedStaticMeshComponent* Layer(AActor* Owner, const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Material, bool bCollision);

	/** Sets a dynamic instance of one material slot and returns it (null without a material). */
	UMaterialInstanceDynamic* Tint(UPrimitiveComponent* Target, int32 Slot, const FLinearColor& Color);

	/** True when the generated art is present. */
	bool IsAvailable();
}
