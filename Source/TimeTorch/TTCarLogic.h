#pragma once

// The kinds of vehicles, for both editions (no Unreal types). Lengths in cm: x ahead, y to the right, z up from the ground, from the middle of the body.
// The shapes are in site/play/cars.mjs (Scripts/art/meshes.py reads them as well), those of the first five in shapes.mjs and meshes.py.

namespace TTCar
{
	enum Id { Sedan, Hatch, Suv, Van, Taxi, Motorcycle, Scooter, Pickup, LightTruck, BoxTruck, DumpTruck, FreightTruck, TankTruck, Buggy, Rover, Hauler, MoonBike, Count };

	/** Whether somebody at the wheel is seen: not behind dark windows, but on a saddle or an open seat. */
	enum class Seat { Hidden, Saddle, Open };
	enum class Tyre { Car, Truck, Bike, Scooter, Rover };
	enum class Motor { Car, Bike, Truck, Electric };

	struct Kind
	{
		const char* Name;
		const char* Mesh;
		double Long, Wide, High;          // half of the length, half of the width, the roof
		double Front, Rear, Rear2;        // the axles; Rear2 = 0: only two
		double Track, Radius;             // from the middle to a wheel (0: one behind the other), size of the wheels
		Tyre Wheels;
		double Push, Top, Brake, Steer;   // m/s² with full throttle, m/s at most, m/s², degrees with a stop at the lock
		double Weight, Tough, Cover;      // against a car; how much slower it gets dents; the part of a shot that reaches who drives
		double Cruise;                    // the part of the speed of the traffic
		int Earth, Space;                 // how often it is seen in the cities and on the Moon or Mars
		double Camera, Eye;               // how far behind and how high the camera is
		Motor Sound; double Pitch;
		int Trailer;                      // -1: none
		Seat Driver;
		double HipX, HipY, HipZ, Back;    // where the hips are, how far the back leans ahead (rad)
		double HandX, HandY, HandZ;       // the hands, to both sides of the hips
		double FootX, FootY, FootZ;
	};

	constexpr Kind Kinds[Count] = {
		{"SEDAN", "SM_Sedan", 220, 95, 150, 138, -138, 0, 80, 35, Tyre::Car, 7, 41.8, 14, 35, 1, 1, 0.6, 1, 6, 0, 720, 180, Motor::Car, 1, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"HATCHBACK", "SM_Hatch", 220, 95, 160, 128, -122, 0, 80, 35, Tyre::Car, 7, 41.8, 14, 35, 1, 1, 0.6, 1, 4, 0, 720, 180, Motor::Car, 1.05, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"SUV", "SM_SUV", 220, 95, 183, 138, -138, 0, 80, 35, Tyre::Car, 7, 41.8, 14, 35, 1.2, 1.2, 0.6, 1, 4, 0, 720, 190, Motor::Car, 0.92, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"VAN", "SM_Van", 220, 95, 216, 138, -138, 0, 80, 35, Tyre::Car, 7, 41.8, 14, 35, 1.3, 1.2, 0.6, 1, 2, 0, 760, 200, Motor::Car, 0.86, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"TAXI", "SM_Taxi", 220, 95, 165, 138, -138, 0, 80, 35, Tyre::Car, 7, 41.8, 14, 35, 1, 1, 0.6, 1, 3, 0, 720, 180, Motor::Car, 1, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"MOTORCYCLE", "SM_Motorcycle", 105, 38, 125, 72, -70, 0, 0, 31, Tyre::Bike, 10.5, 50, 13, 38, 0.22, 0.6, 1, 1.12, 4, 0, 560, 170, Motor::Bike, 1, -1, Seat::Saddle, -24, 0, 92, 0.52, 37, 30, 101, -12, 19, 40},
		{"SCOOTER", "SM_Scooter", 90, 36, 118, 62, -58, 0, 0, 23, Tyre::Scooter, 4.6, 19.5, 11, 38, 0.16, 0.5, 1, 0.82, 3, 0, 520, 165, Motor::Bike, 1.45, -1, Seat::Saddle, -20, 0, 84, 0.06, 32, 27, 104, 20, 13, 38},
		{"PICKUP TRUCK", "SM_Pickup", 255, 97, 186, 160, -160, 0, 81, 38, Tyre::Car, 6.4, 40, 13.5, 34, 1.5, 1.5, 0.55, 1, 3, 0, 800, 200, Motor::Car, 0.8, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"1 TON TRUCK", "SM_LightTruck", 242, 88, 204, 158, -112, 0, 73, 34, Tyre::Car, 5, 33, 12, 36, 1.7, 1.4, 0.55, 0.92, 4, 0, 840, 220, Motor::Truck, 1.3, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"BOX TRUCK", "SM_BoxTruck", 345, 110, 332, 236, -186, 0, 92, 46, Tyre::Truck, 3.8, 28, 10.5, 38, 3.5, 2.2, 0.4, 0.84, 3, 0, 1080, 330, Motor::Truck, 1.05, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"DUMP TRUCK", "SM_DumpTruck", 340, 112, 292, 232, -108, -222, 92, 50, Tyre::Truck, 3.5, 26, 10.5, 38, 5, 2.8, 0.35, 0.8, 2, 0, 1080, 320, Motor::Truck, 0.9, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"FREIGHT TRUCK", "SM_Tractor", 285, 115, 336, 188, -98, -218, 94, 50, Tyre::Truck, 3.2, 27, 10.5, 40, 7, 3, 0.35, 0.82, 1, 0, 1450, 380, Motor::Truck, 0.82, 0, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"TANK TRUCK", "SM_Tractor", 285, 115, 336, 188, -98, -218, 94, 50, Tyre::Truck, 3.2, 27, 10.5, 40, 7, 3, 0.35, 0.82, 1, 0, 1450, 380, Motor::Truck, 0.82, 1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"MOON BUGGY", "SM_Buggy", 168, 98, 150, 116, -116, 0, 84, 42, Tyre::Rover, 6, 24, 12, 36, 0.6, 0.8, 0.9, 1, 0, 5, 700, 190, Motor::Electric, 1.15, -1, Seat::Open, -8, -40, 73, -0.1, 34, 13, 98, 62, 12, 50},
		{"CABIN ROVER", "SM_Rover", 232, 104, 248, 142, -142, 0, 90, 50, Tyre::Rover, 5.2, 27, 12, 35, 1.8, 1.6, 0.5, 1, 0, 6, 840, 240, Motor::Electric, 0.9, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"ORE HAULER", "SM_Hauler", 330, 114, 290, 226, -72, -214, 92, 56, Tyre::Rover, 3.6, 22, 10.5, 38, 4.5, 2.6, 0.4, 0.84, 0, 3, 1080, 320, Motor::Electric, 0.7, -1, Seat::Hidden, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{"MOON BIKE", "SM_MoonBike", 108, 42, 120, 72, -72, 0, 0, 35, Tyre::Rover, 8.5, 32, 12, 38, 0.25, 0.6, 1, 1.08, 0, 4, 560, 170, Motor::Electric, 1.5, -1, Seat::Saddle, -26, 0, 92, 0.42, 34, 30, 104, -6, 22, 42},
	};

	/** What a tractor pulls. Measured from the hitch, to the back; the body itself has no motor and turns after the hitch. */
	struct Load
	{
		const char* Mesh;
		double Hitch, High;           // where the hitch is on the tractor, how high it is
		double Nose, Tail;            // how far the body reaches ahead of the hitch and behind it
		double Wide, Low, Roof;       // half of the width; the body stands between these heights
		double Skirt;                 // from here on to the back there is something below as well
		double Axle1, Axle2;
	};
	constexpr int Loads = 2;
	constexpr Load Trailers[Loads] = {
		{"SM_TrailerBox", -158, 122, 86, 800, 116, 122, 384, 300, 590, 716},
		{"SM_TrailerTank", -158, 122, 84, 780, 114, 122, 366, 300, 570, 696},
	};
	/** So many with a trailer are on the way at once. */
	constexpr int MaxLong = 2;

	constexpr const Kind& Of(int Model) { return Kinds[Model < 0 || Model >= Count ? 0 : Model]; }
	constexpr bool IsBike(int Model) { return Of(Model).Track == 0; }
	/** The police drives sedans, and cabin rovers where there is no air. */
	constexpr int Police(bool bSpace) { return bSpace ? Rover : Sedan; }

	/** A kind for a random number, as often as it is common there. bLong: whether one with a trailer may come. */
	constexpr int Pick(bool bSpace, unsigned Random, bool bLong)
	{
		int Sum = 0;
		for (const Kind& K : Kinds) { if (bLong || K.Trailer < 0) { Sum += bSpace ? K.Space : K.Earth; } }
		int Left = static_cast<int>(Random % static_cast<unsigned>(Sum));
		for (int I = 0; I < Count; ++I)
		{
			const Kind& K = Kinds[I];
			if (!bLong && K.Trailer >= 0) { continue; }
			Left -= bSpace ? K.Space : K.Earth;
			if (Left < 0) { return I; }
		}
		return Sedan;
	}
	/** Kerbside near the start: a car, something with two wheels, a truck, and one more of any kind. */
	constexpr int Parked(bool bSpace, int Place, unsigned Random)
	{
		constexpr int OnEarth[2][3] = {{Motorcycle, LightTruck, Suv}, {Scooter, Pickup, Hatch}}, InSpace[2][3] = {{MoonBike, Hauler, Rover}, {MoonBike, Buggy, Rover}};
		if (Place == 0) { return bSpace ? Buggy : Random % 2 ? Sedan : Hatch; }
		return Place < 4 ? (bSpace ? InSpace : OnEarth)[Random % 2][Place - 1] : Pick(bSpace, Random, false);
	}
	/** How far the camera stays behind something with a trailer matters more than for a car; who drives a long one also needs more room to turn. */
	constexpr bool IsLong(int Model) { return Of(Model).Long > 300 || Of(Model).Trailer >= 0; }
	/** Radius for the push at an end: (l² + w²) / 12 in m². */
	constexpr double Inertia(const Kind& K) { return (4 * K.Long * K.Long + 4 * K.Wide * K.Wide) / 120000.0; }
	/** Air resistance that gives the top speed: Push = Drag × v². */
	constexpr double Drag(const Kind& K) { return K.Push / (K.Top * K.Top); }

	/** The angle between tractor and trailer after a step: the axles of the trailer roll, they do not slide. Yaw and Ahead of the tractor (rad), Speed at the hitch (vx, vy). Returns the new yaw of the trailer. */
	inline double Follow(double TrailerYaw, double HitchVx, double HitchVy, double SinYaw, double CosYaw, double Axle, double Dt)
	{
		return TrailerYaw + (-HitchVx * SinYaw + HitchVy * CosYaw) / Axle * Dt;
	}
	/** More than this much the trailer cannot stand across. */
	constexpr double MaxFold = 1.25;
}
