#include "TTGlass.h"

#include "Engine/World.h"
#include "TTHouses.h"
#include "TTHumanBase.h"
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

namespace
{
	int32 MarksOf(const AActor* Target, FVector (&Out)[3])
	{
		if (const ATTHumanBase* Body = Cast<ATTHumanBase>(Target))
		{
			return Body->GetMarks(Out);
		}
		Out[0] = Target->GetActorLocation() + FVector(0.0, 0.0, 30.0);
		return 1;
	}
}

TTGlass::FAim TTGlass::Aim(const ATTHumanBase* Shooter, const AActor* Target)
{
	const FVector Here = Shooter->GetActorLocation(), Forward = Shooter->GetActorForwardVector();
	const double Size = Shooter->GetActorScale3D().Z;
	const FVector From[2] = {Here + (Forward * 55.0 + FVector(0.0, 0.0, 40.0)) * Size, Here + (Forward * 35.0 + FVector(0.0, 0.0, 66.0)) * Size};
	FVector Marks[3];
	const int32 Count = MarksOf(Target, Marks);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTAim), false, Shooter);
	Params.AddIgnoredActor(Target);
	for (const FVector& Start : From) for (int32 K = 0; K < Count; ++K)
	{
		if (Sees(Shooter, Start, Marks[K], Params))
		{
			return {Start, Marks[K]};
		}
	}
	return {From[0], Marks[0]};
}

bool TTGlass::Spots(const ATTHumanBase* Viewer, const AActor* Target)
{
	const FVector Eye = Viewer->GetActorLocation() + FVector(0.0, 0.0, 60.0 * Viewer->GetActorScale3D().Z);
	FVector Marks[3];
	const int32 Count = MarksOf(Target, Marks);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTSpot), false, Viewer);
	Params.AddIgnoredActor(Target);
	for (int32 K = 0; K < Count; ++K)
	{
		if (Sees(Viewer, Eye, Marks[K], Params))
		{
			return true;
		}
	}
	return false;
}

bool TTGlass::Sees(const UObject* WorldContext, const FVector& From, const FVector& To, const FCollisionQueryParams& Params)
{
	FHitResult Hit;
	return !Trace(WorldContext, Hit, From, To, TT::StaticObjects(), Params);
}
