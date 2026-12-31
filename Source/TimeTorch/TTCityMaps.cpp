// What only the ten other maps have (TTMapLogic.h): their coasts and horizons, ponds, woods, squares and yards, streets without cars and landmarks.
// The browser edition has the same in build() of site/play/city.mjs and outside() of site/play/render.mjs.
#include "TTCityGenerator.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TTArt.h"
#include "TTShared.h"

using namespace TTCity;

namespace
{
	constexpr double MapSH = TTLogic::SidewalkHeight;
	constexpr double PondRadius = 1060.0;
	enum EFar { Peak1, Peak2, Hill, Mesa, Volcano, Crater, FarShapes };

	/** Middle of a park, wood or square: what is planted there keeps its distance from the hedge. */
	double GreenHalf(double Inner) { return Inner * 0.5 - 45.0; }
}

void ATTCityGenerator::DressMap()
{
	const TTMap::Look& View = TTMap::View();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TT::CubePath());
	auto Paving = [this](const TCHAR* Name, UStaticMesh* Mesh, const FLinearColor& Color, float Tile)
	{
		UMaterialInstanceDynamic* Made = TTArt::Make(this, TEXT("M_Paving"), Color);
		Made->SetVectorParameterValue(TEXT("Color2"), TT::ToColor(TTMap::View().Pavement));
		Made->SetScalarParameterValue(TEXT("Tile"), Tile);
		return TTArt::Layer(this, Name, Mesh, Made, true);
	};
	L.Paved = Paving(TEXT("Paved"), Cube, TT::ToColor(View.Path), 42.f);
	L.Square = Paving(TEXT("Square"), Cube, TT::ToColor(View.Path), 45.f);
	CastChecked<UMaterialInstanceDynamic>(L.Square->GetMaterial(0))->SetScalarParameterValue(TEXT("Rings"), 1.f);
	L.Yard = Paving(TEXT("Yard"), Cube, FLinearColor(0.27f, 0.265f, 0.255f), 320.f);
	L.Pond = TTArt::Layer(this, TEXT("Pond"), Cube, TTArt::Material(TEXT("M_Pond")), false);
	L.Ice = TTArt::Layer(this, TEXT("Ice"), Cube, TTArt::Material(TEXT("M_Pond")), true);
	L.Lava = TTArt::Layer(this, TEXT("Lava"), Cube, TTArt::Material(TEXT("M_Lava")), false);
	L.Bollard = TTArt::Layer(this, TEXT("SM_StreetPost"), TTArt::Mesh(TEXT("SM_StreetPost")), nullptr, false);
	L.QuayRail = TTArt::Layer(this, TEXT("SM_QuayRail"), TTArt::Mesh(TEXT("SM_QuayRail")), nullptr, false);
	L.Hull = TTArt::Layer(this, TEXT("Hull"), Cube, nullptr, true);
	L.Hull->SetVisibility(false);

	static const TCHAR* Shapes[TTMap::Shapes] = {nullptr, TEXT("SM_Round"), TEXT("SM_Cone"), TEXT("SM_Pyramid"), TEXT("SM_Container"), TEXT("SM_Dome")};
	for (int32 K = 0; K < TTMap::Shapes; ++K)
	{
		for (int32 Hard = 0; Hard < 2; ++Hard)
		{
			UInstancedStaticMeshComponent* Layer = TTArt::Layer(this, *FString::Printf(TEXT("Part%d%d"), K, Hard), Shapes[K] ? TTArt::Mesh(Shapes[K]) : Cube, TTArt::Material(TEXT("M_Part")), Hard && Shapes[K] != Shapes[4]);
			Layer->SetNumCustomDataFloats(4);
			L.Parts[K][Hard] = Layer;
		}
	}
	static const TCHAR* Horizon[FarShapes] = {TEXT("SM_Peak1"), TEXT("SM_Peak2"), TEXT("SM_Hill"), TEXT("SM_Mesa"), TEXT("SM_Volcano"), TEXT("SM_Crater")};
	for (int32 K = 0; K < FarShapes; ++K)
	{
		L.Far[K] = TTArt::Layer(this, Horizon[K], TTArt::Mesh(Horizon[K]), nullptr, false);
		L.Far[K]->SetNumCustomDataFloats(3);
		L.Far[K]->SetCastShadow(false);
		L.Far[K]->SetAffectDistanceFieldLighting(false);
	}
	for (UInstancedStaticMeshComponent* Flat : {L.Pond, L.Ice, L.Lava, L.Paved, L.Square, L.Yard})
	{
		Flat->SetCastShadow(false);
		Flat->SetAffectDistanceFieldLighting(false);
	}
	L.Bollard->SetCullDistances(12000, 15000);
	L.QuayRail->SetCullDistances(12000, 15000);

	Growth = View.Snow > 0.5 || View.Kind == TTMap::Trees::Rock ? 0.f : View.Beyond == TTMap::Outside::Desert ? 0.12f : View.Beyond == TTMap::Outside::Volcano ? 0.1f : 1.f;
	SignLight = View.bNight ? 3.f : 1.f;
}

const TCHAR* ATTCityGenerator::TreeName(int32 Which)
{
	static const TCHAR* Kinds[6][3] = {{TEXT("SM_Tree1"), TEXT("SM_Tree2"), TEXT("SM_Tree3")}, {TEXT("SM_Pine1"), TEXT("SM_Pine2"), TEXT("SM_Pine1")}, {TEXT("SM_Palm1"), TEXT("SM_Palm2"), TEXT("SM_Palm1")},
		{TEXT("SM_Cactus1"), TEXT("SM_Cactus2"), TEXT("SM_Cactus1")}, {TEXT("SM_Bare1"), TEXT("SM_Bare2"), TEXT("SM_Bare1")}, {TEXT("SM_Rock1"), TEXT("SM_Rock2"), TEXT("SM_Rock1")}};
	return Kinds[static_cast<int32>(TTMap::View().Kind)][FMath::Clamp(Which, 0, 2)];
}

void ATTCityGenerator::GetLamps(TArray<FVector>& Out) const
{
	Out.Reset();
	FTransform At;
	for (int32 K = 0; L.Lamp && K < L.Lamp->GetInstanceCount(); ++K)
	{
		L.Lamp->GetInstanceTransform(K, At, true);
		Out.Add(At.TransformPosition(FVector(178, 0, 735)));
	}
}

void ATTCityGenerator::AddPart(const TTMap::Part& P)
{
	const int32 Kind = static_cast<int32>(P.Kind);
	// The middle of boxes, columns and containers is at 0, cones, pyramids and domes stand on it; a container has its real size.
	const bool bStands = P.Kind == TTMap::Shape::Cone || P.Kind == TTMap::Shape::Pyramid || P.Kind == TTMap::Shape::Dome;
	const FVector Size(P.SX, P.SY, P.SZ), Where(P.X, P.Y, MapSH + P.Z + (bStands ? 0.0 : P.SZ * 0.5));
	const FRotator Turn(0.0, P.Turn, 0.0);
	UInstancedStaticMeshComponent* Layer = L.Parts[Kind][P.bSolid];
	const int32 Index = Layer->AddInstance(FTransform(Turn, Where, P.Kind == TTMap::Shape::Container ? FVector(P.SX / 606.0, P.SY / 244.0, P.SZ / 259.0) : Size / 100.0), true);
	const FLinearColor Color = TT::ToColor(P.Color);
	const float Data[4] = {Color.R, Color.G, Color.B, static_cast<float>(P.Glow)};
	Layer->SetCustomData(Index, MakeArrayView(Data), false);
	if (P.Kind == TTMap::Shape::Container)
	{
		L.Hull->AddInstance(FTransform(Turn, Where, Size / 100.0), true);
	}
}

void ATTCityGenerator::BuildCoast()
{
	const TTMap::Outside Beyond = TTMap::View().Beyond;
	const double GrassEnd = -CityEdge - 1100.0;
	/** A bank of sand that goes down into the sea: Edge is the middle of the shore, Yaw looks to the water. */
	auto Bank = [this](const FVector& Edge, float Yaw, double Length)
	{
		const FVector Out = FRotator(0.f, Yaw, 0.f).Vector();
		L.Sand->AddInstance(FTransform(FRotator(-5.f, Yaw, 0.f), Edge + Out * 1490.0 + FVector(0, 0, -181), FVector(30.0, Length / 100.0, 1.0)), true);
	};
	if (Beyond == TTMap::Outside::Sea || Beyond == TTMap::Outside::Bay)
	{
		// An island. Nobody gets behind the hedge, but everybody sees the beach there.
		const double E = WorldEdge + Coast, N = NorthEdge + Coast, MidX = (ShoreX + N) * 0.5;
		AddBox(L.Sand, FVector((GrassEnd + ShoreX) * 0.5, 0, -51), FVector(GrassEnd - ShoreX, 2 * E, 100));
		AddBox(L.Sand, FVector((NorthEdge + N) * 0.5, 0, -51), FVector(Coast, 2 * E, 100));
		for (const double Side : {-1.0, 1.0})
		{
			AddBox(L.Sand, FVector((GrassEnd + NorthEdge) * 0.5, Side * (WorldEdge + E) * 0.5, -51), FVector(NorthEdge - GrassEnd, Coast, 100));
			Bank(FVector(MidX, Side * E, 0), Side * 90.f, N - ShoreX + 400.0);
		}
		Bank(FVector(ShoreX, 0, 0), 180.f, 2 * E + 400.0);
		Bank(FVector(N, 0, 0), 0.f, 2 * E + 400.0);
		AddBox(L.Water, FVector(0, 0, -95), FVector(480000, 480000, 100));
		return;
	}
	// Land on three sides, only seen from far away.
	AddBox(L.Grass, FVector((NorthEdge + 130000) * 0.5 - 20, 0, -58), FVector(130000 - NorthEdge + 40, 340000, 100));
	for (const double Side : {-1.0, 1.0})
	{
		AddBox(L.Grass, FVector((NorthEdge + GrassEnd) * 0.5, Side * (WorldEdge + 80000), -58), FVector(NorthEdge - GrassEnd, 160000 + 40, 100));
	}
	AddBox(L.Sand, FVector((GrassEnd + ShoreX) * 0.5, 0, -51), FVector(GrassEnd - ShoreX, 340000, 100));
	if (Beyond == TTMap::Outside::Hills || Beyond == TTMap::Outside::Towers)
	{
		Bank(FVector(ShoreX, 0, 0), 180.f, 340000);
		AddBox(L.Water, FVector(-WorldEdge - 150000 + 700, 0, -95), FVector(300000, 400000, 100));
		return;
	}
	// No sea at all: a frozen lake, stones with fire in them, or more of the same land.
	const FVector Middle(ShoreX - 80000, 0, -53), Size(160000, 340000, 100);
	AddBox(L.Grass, Middle, Size); // to stand on: at the edge there is still a step to the wall
	if (UInstancedStaticMeshComponent* Cover = Beyond == TTMap::Outside::Peaks ? L.Pond : Beyond == TTMap::Outside::Volcano ? L.Lava : nullptr)
	{
		AddBox(Cover, Middle + FVector(0, 0, 1.2), Size);
	}
}

void ATTCityGenerator::BuildHorizon(FRandomStream& Rng)
{
	const TTMap::Look& View = TTMap::View();
	const double Shore = ShoreX, MidX = (NorthEdge + Shore) * 0.5, X = (NorthEdge - Shore) * 0.5;
	auto Rand = [&Rng](double Min, double Max) { return static_cast<double>(Rng.FRandRange(static_cast<float>(Min), static_cast<float>(Max))); };
	/** A place outside: A from 0 to 1 once around the city, Out (m) away from its edge. */
	auto Around = [&](double A, double Out)
	{
		const double C = FMath::Cos(A * 2.0 * UE_DOUBLE_PI), S = FMath::Sin(A * 2.0 * UE_DOUBLE_PI), Q = 1.0 / FMath::Max(FMath::Abs(C) / X, FMath::Abs(S) / WorldEdge);
		return FVector(MidX + C * (Q + Out * 100.0), S * (Q + Out * 100.0), -8.0);
	};
	/** Wide and High in metres; Sink: this share of it is below the ground. */
	auto Big = [&](EFar Shape, const FVector& At, double Wide, double High, const FLinearColor& Tint, double Sink = 0.06)
	{
		const int32 Index = L.Far[Shape]->AddInstance(FTransform(FRotator(0.0, Rand(0, 360), 0.0), At - FVector(0, 0, High * 100.0 * Sink), FVector(Wide, Wide, High)), true);
		const float Data[3] = {Tint.R, Tint.G, Tint.B};
		L.Far[Shape]->SetCustomData(Index, MakeArrayView(Data), false);
	};
	auto Wood = [&](int32 Count, double From, double To, double Small, double Large)
	{
		TArray<FTransform> All[3];
		for (int32 K = 0; K < Count; ++K)
		{
			const double Out = From + (To - From) * FMath::Pow(static_cast<double>(Rng.FRand()), 1.4);
			const FVector At = Around(Rand(0, 1), Out);
			if (At.X > Shore + 250.0 || View.Beyond == TTMap::Outside::Desert || View.Beyond == TTMap::Outside::Forest || View.Beyond >= TTMap::Outside::Moon) // elsewhere there is water, ice or fire in the south
			{
				All[Rng.RandRange(0, 2)].Add(FTransform(FRotator(0.0, Rand(0, 360), 0.0), At, FVector(Rand(Small, Large))));
			}
		}
		for (int32 K = 0; K < 3; ++K)
		{
			L.FarTrees[K]->AddInstances(All[K], false, true);
		}
	};
	auto TowersAt = [&](int32 Count, double From, double To, double Least, double Most, bool bLand)
	{
		for (int32 K = 0; K < Count; ++K)
		{
			const FVector At = Around(bLand ? Rand(-0.36, 0.36) : Rand(0, 1), Rand(From, To));
			const FLinearColor Wall = TT::ToColor(View.Walls[Rng.RandRange(0, 4)]) * Rng.FRandRange(0.7f, 1.05f);
			const double High = FMath::RoundToDouble(Rand(Least, Most) / 3.4) * 340.0, SizeX = Rand(1800, 4000), SizeY = Rand(1800, 4000);
			AddBuilding(At, FVector(SizeX, SizeY, High), Rng.RandRange(0, 3), Wall, View.bNight ? 0.6f : 0.25f, false);
		}
	};
	auto Huts = [&](int32 Count)
	{
		for (int32 K = 0; K < Count; ++K)
		{
			Place(L.Houses[Rng.RandRange(0, 2)], Around(Rand(-0.35, 0.35), Rand(20, 300)), static_cast<float>(Rand(0, 360)), static_cast<float>(Rand(0.85, 1.15)));
		}
	};
	const FLinearColor Green(static_cast<float>(View.Ground2.R / 0.3), static_cast<float>(View.Ground2.G / 0.3), static_cast<float>(View.Ground2.B / 0.3)), White = FLinearColor::White;
	switch (View.Beyond)
	{
	case TTMap::Outside::Sea: // small islands, and palms on the beach
		Wood(190, 3, 34, 0.9, 1.4);
		for (int32 K = 0; K < 9; ++K) { Big(Hill, Around(K / 9.0 + Rand(-0.03, 0.03), Rand(330, 640)), Rand(50, 120), Rand(16, 48), Green, 0.2); }
		break;
	case TTMap::Outside::Bay: // the other shore
		Wood(90, 4, 34, 0.8, 1.2);
		TowersAt(190, 430, 640, 30, 190, false);
		break;
	case TTMap::Outside::Peaks:
		for (int32 K = 0; K < 34; ++K)
		{
			const bool bNear = (K & 1) != 0;
			Big(bNear ? Peak2 : Peak1, Around(K / 34.0 + Rand(-0.01, 0.01), bNear ? Rand(260, 330) : Rand(430, 600)), bNear ? Rand(120, 170) : Rand(200, 300), bNear ? Rand(70, 130) : Rand(170, 330), White);
		}
		Wood(1500, 14, 210, 1.0, 1.8);
		Huts(36);
		break;
	case TTMap::Outside::Desert:
		for (int32 K = 0; K < 17; ++K) { Big(Mesa, Around(K / 17.0 + Rand(-0.02, 0.02), Rand(260, 620)), Rand(50, 130), Rand(45, 130), White, 0.02); }
		for (int32 K = 0; K < 26; ++K) { Big(Hill, Around(Rand(0, 1), Rand(130, 420)), Rand(60, 130), Rand(5, 16), Green, 0.2); }
		Wood(220, 14, 260, 0.9, 1.7);
		break;
	case TTMap::Outside::Towers:
		Wood(900, 14, 90, 0.9, 1.5);
		TowersAt(230, 90, 520, 26, 230, true);
		break;
	case TTMap::Outside::Hills:
		for (int32 K = 0; K < 30; ++K) { Big(Hill, Around(Rand(-0.34, 0.34), K & 1 ? Rand(240, 330) : Rand(420, 640)), Rand(140, 260), K & 1 ? Rand(24, 50) : Rand(50, 105), Green, 0.12); }
		Wood(1300, 14, 220, 1.0, 1.8);
		Huts(80);
		break;
	case TTMap::Outside::Volcano:
		Big(Volcano, Around(0.06, 520), 470, 330, White, 0.01);
		for (int32 K = 0; K < 16; ++K) { Big(Mesa, Around(K / 16.0 + 0.1, Rand(280, 560)), Rand(50, 110), Rand(20, 70), FLinearColor(0.17f, 0.24f, 0.42f), 0.05); }
		Wood(420, 14, 220, 1.0, 1.7);
		break;
	case TTMap::Outside::Forest:
		Wood(7500, 7, 200, 1.1, 2.2);
		for (int32 K = 0; K < 30; ++K) { Big(Hill, Around(K / 30.0, Rand(270, 480)), Rand(140, 230), Rand(34, 90), FLinearColor(0.10f, 0.23f, 0.10f), 0.1); }
		break;
	case TTMap::Outside::Moon: // old round hills with craters, near and far
		for (int32 K = 0; K < 44; ++K)
		{
			const bool bNear = (K & 1) != 0;
			const float Grey = Rng.FRandRange(0.62f, 0.86f);
			Big(Crater, Around(K / 44.0 + Rand(-0.01, 0.01), bNear ? Rand(230, 330) : Rand(470, 700)), bNear ? Rand(90, 150) : Rand(180, 300), bNear ? Rand(16, 38) : Rand(60, 135), FLinearColor(Grey, Grey, Grey * 1.02f), 0.08);
		}
		Wood(900, 10, 240, 0.7, 2.6);
		break;
	case TTMap::Outside::Mars: // the walls of a wide valley, dunes and stones
		for (int32 K = 0; K < 22; ++K)
		{
			const bool bNear = (K & 1) != 0;
			Big(Mesa, Around(K / 22.0 + Rand(-0.015, 0.015), bNear ? Rand(300, 400) : Rand(480, 680)), bNear ? Rand(50, 100) : Rand(130, 230), bNear ? Rand(30, 70) : Rand(90, 170), FLinearColor(0.84f, 0.70f, 0.60f), 0.02);
		}
		for (int32 K = 0; K < 34; ++K) { Big(Hill, Around(Rand(0, 1), Rand(120, 420)), Rand(50, 120), Rand(4, 14), FLinearColor(1.30f, 0.60f, 0.31f), 0.2); }
		Big(Volcano, Around(0.93, 640), 430, 210, FLinearColor(0.62f, 0.42f, 0.34f), 0.01); // it has been cold for a long time
		Wood(1000, 10, 260, 0.6, 2.3);
		break;
	default:
		break;
	}
}

void ATTCityGenerator::BuildPondBlock(const FVector& C, double Block)
{
	// Everything but the square around the pond, then strips that follow its round shore.
	const double R = PondRadius, Rest = (Block * 0.5 - R), Off = (Block * 0.5 + R) * 0.5;
	for (const double S : {-1.0, 1.0})
	{
		AddBox(L.Pavement, C + FVector(S * Off, 0, MapSH * 0.5), FVector(Rest, Block, MapSH));
		AddBox(L.Pavement, C + FVector(0, S * Off, MapSH * 0.5), FVector(2 * R, Rest, MapSH));
	}
	constexpr int32 Strips = 20;
	const double Wide = 2 * R / Strips;
	for (int32 K = 0; K < Strips; ++K)
	{
		const double X = -R + (K + 0.5) * Wide, Half = FMath::Sqrt(FMath::Max(0.0, R * R - X * X)), Long = R - Half;
		if (Long > 1.0)
		{
			for (const double S : {-1.0, 1.0})
			{
				AddBox(L.Pavement, C + FVector(X, S * (R + Half) * 0.5, MapSH * 0.5), FVector(Wide, Long, MapSH));
			}
		}
	}
	AddBox(L.Pond, C + FVector(0, 0, 3), FVector(2 * R, 2 * R, 5));
}

void ATTCityGenerator::BuildGreen(char Letter, const FVector& C, double Inner, FRandomStream& Rng)
{
	const double Half = GreenHalf(Inner);
	auto Rand = [&Rng](double Min, double Max) { return static_cast<double>(Rng.FRandRange(static_cast<float>(Min), static_cast<float>(Max))); };
	auto Bench = [&](double X, double Y, double Yaw) { Place(L.Bench, C + FVector(X, Y, 3), static_cast<float>(Yaw), 1.f); };
	if (Letter == 'L')
	{
		// The pond is a hole in the lawn (or a sheet of ice on it), with a rim of stones and a path around it.
		const double R = PondRadius;
		const bool bIce = TTMap::View().Snow >= 0.5;
		if (bIce)
		{
			AddBox(L.Grass, C + FVector(0, 0, 2), FVector(Inner, Inner, 4));
			for (int32 K = 0; K < 6; ++K) // turned squares make a round sheet
			{
				AddBox(L.Ice, C + FVector(0, 0, 3.0 + 0.02 * K), FVector(R * 1.93, R * 0.66, 5), K * 30.f);
			}
			AddBox(L.Ice, C + FVector(0, 0, 3.2), FVector(R * 1.42, R * 1.42, 5), 45.f);
			AddBox(L.Ice, C + FVector(0, 0, 3.22), FVector(R * 1.42, R * 1.42, 5), 15.f);
			AddBox(L.Ice, C + FVector(0, 0, 3.24), FVector(R * 1.42, R * 1.42, 5), 75.f);
		}
		else
		{
			const double Rest = Inner * 0.5 - R, Off = (Inner * 0.5 + R) * 0.5;
			for (const double S : {-1.0, 1.0})
			{
				AddBox(L.Grass, C + FVector(S * Off, 0, 2), FVector(Rest, Inner, 4));
				AddBox(L.Grass, C + FVector(0, S * Off, 2), FVector(2 * R, Rest, 4));
			}
			constexpr int32 Strips = 20;
			for (int32 K = 0; K < Strips; ++K)
			{
				const double Wide = 2 * R / Strips, X = -R + (K + 0.5) * Wide, Open = FMath::Sqrt(FMath::Max(0.0, R * R - X * X)), Long = R - Open;
				for (const double S : {-1.0, 1.0})
				{
					AddBox(L.Grass, C + FVector(X, S * (R + Open) * 0.5, 2), FVector(Wide, FMath::Max(1.0, Long), 4));
				}
			}
		}
		constexpr int32 Stones = 44;
		for (int32 K = 0; K < Stones; ++K)
		{
			const double A = 360.0 * K / Stones;
			const FVector Out = FRotator(0.0, A, 0.0).Vector();
			AddBox(L.Kerb, C + Out * (R + 22) + FVector(0, 0, -4), FVector(92, 2 * UE_DOUBLE_PI * (R + 66) / Stones - 3, 24), static_cast<float>(A));
			AddBox(L.Path, C + Out * (R + 205) + FVector(0, 0, 4.0 + 0.03 * (K & 1)), FVector(280, 2 * UE_DOUBLE_PI * (R + 350) / Stones, 3), static_cast<float>(A));
		}
		for (int32 K = 0; K < 4; ++K)
		{
			const FVector Dir = FRotator(0.f, 90.f * K, 0.f).Vector(), Side(-Dir.Y, Dir.X, 0);
			AddBox(L.Path, C + Dir * ((Inner * 0.5 + 30 + R + 330) * 0.5) + FVector(0, 0, 3.9), FVector(Inner * 0.5 + 30 - R - 330, 260, 3), 90.f * K);
			const FVector Seat = Dir * 1470 + Side * 320;
			Bench(Seat.X, Seat.Y, 90.0 * K + 180.0);
		}
		for (int32 K = 0; K < 26; ++K)
		{
			const double A = K * 2.4 + Rand(-0.3, 0.3), D = Rand(1460, 2300), X = FMath::Cos(A) * D, Y = FMath::Sin(A) * D;
			if (FMath::Abs(X) < Half - 140 && FMath::Abs(Y) < Half - 140 && FMath::Min(FMath::Abs(X), FMath::Abs(Y)) > 190)
			{
				AddTree(C + FVector(X, Y, 3), static_cast<float>(Rand(0.8, 1.3)), Rng, true);
			}
		}
	}
	else if (Letter == 'W')
	{
		AddBox(L.Grass, C + FVector(0, 0, 2), FVector(Inner, Inner, 4));
		for (const float Yaw : {45.f, -45.f})
		{
			AddBox(L.Path, C + FVector(0, 0, Yaw > 0.f ? 4.0 : 4.1), FVector(Inner * 1.30, 230, 3), Yaw);
		}
		for (int32 K = 0; K < 44; ++K)
		{
			const double X = Rand(-Half + 100, Half - 100), Y = Rand(-Half + 100, Half - 100);
			if (FMath::Abs(FMath::Abs(X) - FMath::Abs(Y)) > 160) // two ways lead through it from corner to corner
			{
				AddTree(C + FVector(X, Y, 3), static_cast<float>(Rand(0.85, 1.65)), Rng, true);
			}
		}
	}
	else if (Letter == 'S')
	{
		AddBox(L.Square, C + FVector(0, 0, 1), FVector(Inner, Inner, 2));
		for (const double A : {-1.0, 1.0}) for (const double B : {-1.0, 1.0})
		{
			Place(L.Planter, C + FVector(A * 1250, B * 1250, 2), 0.f, 1.f);
			AddBox(L.Blocker, C + FVector(A * 1250, B * 1250, 40), FVector(200, 200, 80));
			AddTree(C + FVector(A * 1250, B * 520, 2), static_cast<float>(Rand(0.7, 0.9)), Rng, true);
			AddTree(C + FVector(A * 520, B * 1250, 2), static_cast<float>(Rand(0.7, 0.9)), Rng, true);
			Place(L.Lamp, C + FVector(A * 1650, B * 880, 2), A > 0 ? 180.f : 0.f, 1.f);
			AddBox(L.Blocker, C + FVector(A * 1650, B * 880, 150), FVector(24, 24, 300));
			Bench(A * 1020, B * 860, A > 0 ? 180.0 : 0.0);
			Bench(A * 860, B * 1020, B > 0 ? -90.0 : 90.0);
		}
	}
	else // 'Y': the containers and cranes come with the landmarks
	{
		AddBox(L.Yard, C + FVector(0, 0, 1), FVector(Inner, Inner, 2));
		for (const double S : {-1.0, 1.0})
		{
			AddBox(L.Yellow, C + FVector(S * 1840, 0, 2.4), FVector(16, 3696, 1));
			AddBox(L.Yellow, C + FVector(0, S * 1840, 2.4), FVector(3696, 16, 1));
		}
	}
	if (Letter == 'L' || Letter == 'W')
	{
		const float Z = static_cast<float>(C.Z + 4);
		for (const double SX : {-1.0, 1.0}) for (const double SY : {-1.0, 1.0})
		{
			// Beside the pond only the corners are lawn.
			const double From = Letter == 'L' ? 980.0 : 170.0;
			ScatterGrass(FVector2D(C.X + FMath::Min(SX * From, SX * Half), C.Y + FMath::Min(SY * From, SY * Half)), FVector2D(C.X + FMath::Max(SX * From, SX * Half), C.Y + FMath::Max(SY * From, SY * Half)), Z, Letter == 'L' ? 260 : 620, Rng);
		}
	}
}

void ATTCityGenerator::BuildWays(FRandomStream& Rng)
{
	auto Rand = [&Rng](double Min, double Max) { return static_cast<double>(Rng.FRandRange(static_cast<float>(Min), static_cast<float>(Max))); };
	const double W = TTMap::Lane, Pitch = TTLogic::Pitch, Bridge = TTMap::Bridge;
	/** Covers a piece of a street between two corners. */
	auto Cover = [&](const FVector& A, const FVector& B, TTMap::Way Kind)
	{
		const FVector Low = A.ComponentMin(B), High = A.ComponentMax(B), Mid = (Low + High) * 0.5, Size = High - Low;
		if (Size.X < 1.0 || Size.Y < 1.0)
		{
			return;
		}
		if (Kind == TTMap::Way::Canal)
		{
			const bool bIce = TTMap::View().Snow >= 0.5;
			AddBox(bIce ? L.Ice : L.Pond, FVector(Mid.X, Mid.Y, 2.5), FVector(Size.X, Size.Y, 5));
			return;
		}
		AddBox(Kind == TTMap::Way::Lawn ? L.Grass : L.Paved, FVector(Mid.X, Mid.Y, MapSH * 0.5), FVector(Size.X, Size.Y, MapSH));
	};
	for (int32 I = 0; I < TTLogic::GridLines; ++I)
	{
		for (int32 J = 0; J < TTLogic::GridLines; ++J)
		{
			const FVector Node = TT::ToVector(TTLogic::NodePos(TTLogic::Node(I, J)));
			if (const TTMap::Way Fill = TTMap::FillOf(I, J); Fill != TTMap::Way::Street)
			{
				Cover(Node - FVector(W, W, 0), Node + FVector(W, W, 0), Fill);
				if (Fill == TTMap::Way::Lawn)
				{
					AddBox(L.Path, Node + FVector(0, 0, MapSH), FVector(2 * W, 230, 3));
					AddBox(L.Path, Node + FVector(0, 0, MapSH + 0.1), FVector(230, 2 * W, 3));
				}
			}
			for (const bool bNorth : {true, false})
			{
				if ((bNorth ? I : J) >= TTLogic::Blocks)
				{
					continue;
				}
				const TTMap::Way Kind = TTMap::WayAt(I, J, bNorth);
				if (Kind == TTMap::Way::Street)
				{
					continue;
				}
				// U along the way from this crossing to the next, V across.
				auto At = [&](double U, double V, double Z = 0.0) { return Node + (bNorth ? FVector(U, V, Z) : FVector(V, U, Z)); };
				auto Size = [&](double U, double V, double Z) { return bNorth ? FVector(U, V, Z) : FVector(V, U, Z); };
				auto Post = [&](double U, double V, double Thick, double High) { AddBox(L.Blocker, At(U, V, MapSH + High * 0.5), FVector(Thick, Thick, High)); };
				auto LampAt = [&](double U, double V)
				{
					// The arm reaches over the way.
					Place(L.Lamp, At(U, V, MapSH), static_cast<float>(bNorth ? (V > 0 ? -90.0 : 90.0) : (V > 0 ? 180.0 : 0.0)), 1.f);
					Post(U, V, 24, 300);
				};
				const bool Ends[2] = {TTMap::Arms(I, J) > 0, TTMap::Arms(I + (bNorth ? 1 : 0), J + (bNorth ? 0 : 1)) > 0};
				if (Kind == TTMap::Way::Canal)
				{
					Cover(At(Ends[0] ? Bridge : W, -W), At(Pitch - (Ends[1] ? Bridge : W), W), Kind);
					// Railings on both banks, with openings between them; the water is on the side of +Y of the mesh.
					for (const double V : {-W - 25.0, W + 25.0})
					{
						for (double U = Bridge + 310.0; U < Pitch - Bridge - 200.0; U += 530.0)
						{
							Place(L.QuayRail, At(U, V, MapSH), static_cast<float>((bNorth ? 0.0 : 90.0) + ((V > 0.0) == bNorth ? 180.0 : 0.0)), 1.f);
							AddBox(L.Hull, At(U, V, MapSH + 50.0), Size(420.0, 12.0, 100.0));
						}
					}
					for (int32 E = 0; E < 2; ++E)
					{
						if (!Ends[E])
						{
							continue;
						}
						auto U = [&](double V) { return E ? Pitch - V : V; };
						Cover(At(U(W), -W), At(U(Bridge), W), TTMap::Way::Paved);
						// Its wall over the water.
						const FVector Wall = At(U(Bridge - 20), 0);
						auto Stone = [&](double Z, double Thick, double High, TTMap::Rgb Color, bool bSolid)
						{
							const FVector S = Size(Thick, 2 * W, High);
							AddPart({TTMap::Shape::Box, Wall.X, Wall.Y, Z, S.X, S.Y, High, 0.0, Color, 0.0, bSolid});
						};
						Stone(-MapSH, 40, 75 + MapSH, {0.46, 0.42, 0.37}, true);
						Stone(75, 52, 10, {0.56, 0.53, 0.48}, true);
						LampAt(U(Bridge - 110), -640);
						LampAt(U(Bridge - 110), 640);
					}
					continue;
				}
				Cover(At(W, -W), At(Pitch - W, W), Kind);
				for (int32 E = 0; E < 2; ++E)
				{
					for (const double V : {-460.0, -230.0, 0.0, 230.0, 460.0})
					{
						if (Ends[E])
						{
							Place(L.Bollard, At(E ? Pitch - 760 : 760, V, MapSH), 0.f, 1.f);
							Post(E ? Pitch - 760 : 760, V, 22, 95);
						}
					}
				}
				if (Kind == TTMap::Way::Lawn)
				{
					AddBox(L.Path, At(Pitch * 0.5, 0, MapSH), Size(Pitch - 2 * W, 230, 3));
					for (int32 K = 0; K < 7; ++K)
					{
						const double U = Rand(1300, 4700), V = Rand(160, 560) * (K & 1 ? 1 : -1);
						AddTree(At(U, V, MapSH), static_cast<float>(Rand(0.85, 1.35)), Rng, true);
					}
					for (const double V : {-1.0, 1.0}) // none on the path
					{
						const FVector A = At(W, V * 145), B = At(Pitch - W, V * (W - 20));
						ScatterGrass(FVector2D(A.ComponentMin(B)), FVector2D(A.ComponentMax(B)), static_cast<float>(MapSH), 190, Rng);
					}
					continue;
				}
				for (const double V : {-1.0, 1.0})
				{
					AddBox(L.Pavement, At(Pitch * 0.5, V * 630, MapSH * 0.5 + 0.3), Size(Pitch - 2 * W, 140, MapSH));
					for (const double U : {1400.0, 2200.0, 3800.0, 4600.0})
					{
						AddTree(At(U, V * 360, MapSH), static_cast<float>(Rand(0.68, 0.86)), Rng, true);
						AddBox(L.Grass, At(U, V * 360, MapSH * 0.5 + 0.8), FVector(120, 120, MapSH));
					}
					for (const double U : {1800.0, 4200.0})
					{
						Place(L.Bench, At(U, V * 360, MapSH), static_cast<float>(bNorth ? (V > 0 ? -90.0 : 90.0) : (V > 0 ? 180.0 : 0.0)), 1.f);
					}
				}
				LampAt(2600, -360);
				LampAt(3400, 360);
			}
		}
	}
}
