#include "TTGlass.h"

#include "Engine/World.h"
#include "TTHouses.h"
#include "TTShared.h"

bool TTGlass::Trace(const UObject* WorldContext, FHitResult& Hit, const FVector& From, const FVector& To, const FCollisionObjectQueryParams& Objects, const FCollisionQueryParams& Params, TArray<FPane>* Panes)
{
	const UWorld* World = WorldContext->GetWorld();
	const ATTHouses* Houses = ATTHouses::Get(WorldContext);
	const FVector Dir = (To - From).GetSafeNormal();
	const double Whole = FVector::Dist(From, To);
	FVector Start = From;
	// Into a house and out of it again, and into the next one.
	for (int32 K = 0; K < 10; ++K)
	{
		if (!World->LineTraceSingleByObjectType(Hit, Start, To, Objects, Params))
		{
			return false;
		}
		FVector Beyond;
		FPane Pane;
		if (!Houses || Hit.bStartPenetrating || !Houses->Through(Hit, Dir, Beyond, Pane))
		{
			break;
		}
		if (Panes)
		{
			Pane.Beyond = Beyond;
			Panes->Add(Pane);
		}
		if (FVector::Dist(From, Beyond) >= Whole)
		{
			return false;
		}
		Start = Beyond;
	}
	Hit.TraceStart = From;
	Hit.Distance = static_cast<float>(FVector::Dist(From, Hit.Location));
	Hit.Time = Whole > 0.0 ? static_cast<float>(Hit.Distance / Whole) : 0.f;
	return true;
}

bool TTGlass::Shot(const UObject* WorldContext, FHitResult& Hit, const FVector& From, const FVector& To, const FCollisionQueryParams& Params, TArray<FPane>* Through)
{
	TArray<FPane> Panes;
	const bool bHit = Trace(WorldContext, Hit, From, To, TT::ShotObjects(), Params, &Panes);
	if (ATTHouses* Houses = Panes.IsEmpty() ? nullptr : ATTHouses::Get(WorldContext))
	{
		Houses->Shatter(Panes);
	}
	if (Through)
	{
		Through->Append(Panes);
	}
	return bHit;
}

bool TTGlass::Sees(const UObject* WorldContext, const FVector& From, const FVector& To, const FCollisionQueryParams& Params)
{
	FHitResult Hit;
	return !Trace(WorldContext, Hit, From, To, TT::StaticObjects(), Params);
}
