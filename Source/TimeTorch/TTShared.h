// Small helpers shared by the Time Torch gameplay classes.
#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Engine/EngineTypes.h"
#include "TTCoreLogic.h"

namespace TT
{
	// Engine content that ships with every Unreal install: the prototype uses no imported assets.
	inline const TCHAR* CubePath() { return TEXT("/Engine/BasicShapes/Cube.Cube"); }
	inline const TCHAR* SpherePath() { return TEXT("/Engine/BasicShapes/Sphere.Sphere"); }
	inline const TCHAR* CylinderPath() { return TEXT("/Engine/BasicShapes/Cylinder.Cylinder"); }
	inline const TCHAR* ConePath() { return TEXT("/Engine/BasicShapes/Cone.Cone"); }
	/** Letters that shine by themselves. */
	inline const TCHAR* SignMaterialPath() { return TEXT("/Engine/EngineMaterials/UnlitText.UnlitText"); }
	inline const TCHAR* BaseMaterialPath() { return TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"); }

	/** Vector parameter exposed by BasicShapeMaterial. */
	inline FName ColorParam() { return FName(TEXT("Color")); }

	inline FVector ToVector(const TTLogic::Vec2& V, double Z = 0.0) { return FVector(V.X, V.Y, Z); }
	inline TTLogic::Vec2 ToVec2(const FVector& V) { return TTLogic::Vec2(V.X, V.Y); }

	/**
	 * For a light that somebody can stand right beside: the usual light has no limit close to the lamp (twice as near, four times as bright)
	 * and burnt arms and faces. This one is Peak at the lamp and gets thinner from there; the larger Exponent, the sooner.
	 */
	template <typename LightType>
	void SoftLight(LightType* Light, float Peak, float Exponent)
	{
		Light->bUseInverseSquaredFalloff = false;
		Light->LightFalloffExponent = Exponent;
		Light->SetIntensity(Peak);
	}
	inline FLinearColor ToColor(const TTMap::Rgb& C) { return FLinearColor(static_cast<float>(C.R), static_cast<float>(C.G), static_cast<float>(C.B)); }

	// ECC_WorldDynamic is used only by the invisible touch spheres of the Bitcoin box and the pickups. Object
	// queries ignore collision responses, so including it would let those spheres stop bullets and lift wheels.

	/** Everything a bullet can hit. */
	inline FCollisionObjectQueryParams ShotObjects()
	{
		FCollisionObjectQueryParams P;
		P.AddObjectTypesToQuery(ECC_WorldStatic);
		P.AddObjectTypesToQuery(ECC_Pawn);
		P.AddObjectTypesToQuery(ECC_PhysicsBody);
		P.AddObjectTypesToQuery(ECC_Vehicle);
		return P;
	}

	/** Surfaces a wheel can stand on (never people). */
	inline FCollisionObjectQueryParams GroundObjects()
	{
		FCollisionObjectQueryParams P;
		P.AddObjectTypesToQuery(ECC_WorldStatic);
		P.AddObjectTypesToQuery(ECC_PhysicsBody);
		P.AddObjectTypesToQuery(ECC_Vehicle);
		return P;
	}

	/** Only the city geometry: used for line-of-sight checks. */
	inline FCollisionObjectQueryParams StaticObjects()
	{
		FCollisionObjectQueryParams P;
		P.AddObjectTypesToQuery(ECC_WorldStatic);
		return P;
	}

	/** Things an AI driver must brake for. */
	inline FCollisionObjectQueryParams TrafficObstacleObjects()
	{
		FCollisionObjectQueryParams P;
		P.AddObjectTypesToQuery(ECC_Pawn);
		P.AddObjectTypesToQuery(ECC_PhysicsBody);
		P.AddObjectTypesToQuery(ECC_Vehicle);
		return P;
	}
}
