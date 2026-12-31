#pragma once
// Grenades and rockets: how they fly, when they burst and whom that hurts.
// Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web. site/play/blast.mjs is its port. Units: cm.

#include "TTMazeLogic.h"
#include "TTRuleLogic.h"

namespace TTBlast
{
	using TTWeapons::Weapon;

	struct Kind
	{
		double Speed;   // when it leaves the hand or the tube
		double Lift;    // degrees above the aim
		double Gravity;
		double Bounce;  // so much of the speed towards a wall comes back, and
		double Slide;   // so much of the speed along it is left
		double Fuse;    // seconds; a rocket that meets nothing bursts then as well
		double Radius;  // nobody is hurt further away
		double Core;    // the full damage up to here
		double Edge;    // share of the damage at the end of the radius
		double Body;    // how thick it is
		bool bOnTouch;  // bursts on whatever it meets
	};
	inline bool Is(Weapon W) { return W == Weapon::Grenade || W == Weapon::Bazooka; }
	inline const Kind& Of(Weapon W)
	{
		static const Kind Grenade = {1700.0, 9.0, 980.0, 0.38, 0.62, 2.2, 620.0, 170.0, 0.2, 6.0, false};
		static const Kind Rocket = {4600.0, 0.0, 40.0, 0.0, 0.0, 2.4, 560.0, 190.0, 0.25, 8.0, true};
		return W == Weapon::Bazooka ? Rocket : Grenade;
	}

	constexpr double Own = 0.45;    // so much of it reaches the player who has caused it
	constexpr double Noise = 6000.0; // everybody hears it this far away
	constexpr double Shake = 2600.0; // and the picture trembles up to here

	/** Damage at a distance from the middle; walls are up to the edition. */
	inline double DamageAt(Weapon W, double Distance)
	{
		const Kind& K = Of(W);
		const double Full = TTWeapons::Spec(W).Damage;
		if (Distance >= K.Radius) return 0.0;
		return Distance <= K.Core ? Full : Full * (1.0 - (1.0 - K.Edge) * (Distance - K.Core) / (K.Radius - K.Core));
	}

	struct Vec3 { double X = 0.0, Y = 0.0, Z = 0.0; };
	struct Flight { Vec3 At, Speed; double Age = 0.0; };
	/** Aim: a unit vector. */
	inline Flight Launch(Weapon W, const Vec3& From, const Vec3& Aim)
	{
		const Kind& K = Of(W);
		const double Flat = std::sqrt(Aim.X * Aim.X + Aim.Y * Aim.Y), Up = std::min(1.45, std::atan2(Aim.Z, Flat) + K.Lift * 3.14159265358979 / 180.0), L = std::max(Flat, 1e-6);
		return {From, {Aim.X / L * std::cos(Up) * K.Speed, Aim.Y / L * std::cos(Up) * K.Speed, std::sin(Up) * K.Speed}, 0.0};
	}
	/** Where it would be after a step if nothing is in the way. */
	inline Vec3 Step(Flight& F, const Kind& K, double Dt)
	{
		const double Pull = K.Gravity * TTRule::Now().Gravity;
		F.Age += Dt;
		const Vec3 To{F.At.X + F.Speed.X * Dt, F.At.Y + F.Speed.Y * Dt, F.At.Z + F.Speed.Z * Dt - 0.5 * Pull * Dt * Dt};
		F.Speed.Z -= Pull * Dt;
		return To;
	}
	/** N: the direction in which the wall or floor looks. */
	inline void Bounce(Flight& F, const Kind& K, const Vec3& N)
	{
		const double Into = F.Speed.X * N.X + F.Speed.Y * N.Y + F.Speed.Z * N.Z;
		const Vec3 Along{F.Speed.X - N.X * Into, F.Speed.Y - N.Y * Into, F.Speed.Z - N.Z * Into};
		const double Back = -Into > 60.0 ? -Into * K.Bounce : 0.0; // it comes to rest
		F.Speed = {Along.X * K.Slide + N.X * Back, Along.Y * K.Slide + N.Y * Back, Along.Z * K.Slide + N.Z * Back};
	}
} // namespace TTBlast
