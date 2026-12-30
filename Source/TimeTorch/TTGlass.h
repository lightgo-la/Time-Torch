// Rays that go through the windows of the houses. The walls are solid for everything that walks and drives; who looks or shoots uses these.
#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"

class ATTHumanBase;

namespace TTGlass
{
	/** The place at which a ray went through a window. */
	struct FPane
	{
		int32 House = INDEX_NONE;
		int32 Level = 0;
		int32 Side = 0; // 0 looks along X, 1 along Y,
		int32 Sign = 1; // forwards or backwards
		int32 Pane = 0;
		FVector At = FVector::ZeroVector;
		/** Where the ray comes out of the wall. */
		FVector Beyond = FVector::ZeroVector;

		bool IsSame(const FPane& O) const { return House == O.House && Level == O.Level && Side == O.Side && Sign == O.Sign && Pane == O.Pane; }
		FVector Out() const { return Side ? FVector(0.0, Sign, 0.0) : FVector(Sign, 0.0, 0.0); }
	};

	/** As LineTraceSingleByObjectType, but windows are open. Panes: those the ray has gone through. */
	bool Trace(const UObject* WorldContext, FHitResult& Hit, const FVector& From, const FVector& To, const FCollisionObjectQueryParams& Objects, const FCollisionQueryParams& Params, TArray<FPane>* Panes = nullptr);
	/** A bullet on its way: the glass breaks. Through: the windows it has gone through, added to what is in there. */
	bool Shot(const UObject* WorldContext, FHitResult& Hit, const FVector& From, const FVector& To, const FCollisionQueryParams& Params, TArray<FPane>* Through = nullptr);
	/** Where a shot of somebody at somebody else starts and where it goes: from the weapon, or from the eye when a sill is in the way of the weapon; at the chest, the head, or the head that looks out of a window. */
	struct FAim { FVector From, To; };
	FAim Aim(const ATTHumanBase* Shooter, const AActor* Target);
	/** Does somebody see something of somebody else? */
	bool Spots(const ATTHumanBase* Viewer, const AActor* Target);
	/** Nothing of the city is between two places. */
	bool Sees(const UObject* WorldContext, const FVector& From, const FVector& To, const FCollisionQueryParams& Params);
}
