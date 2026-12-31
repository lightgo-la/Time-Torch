#pragma once

// What the special kinds of machines and zombies do. Pure C++ rules without engine types; the offline tests compile this file
// directly. Every kind asks for another answer: step out of the beam, leave the cover, walk around the shield, find the medic first.

#include "TTBlastLogic.h"
#include "TTMazeLogic.h"

namespace TTKind
{
	using TTWeapons::RobberType;

	// ---- machines ----

	/** The sniper shows where the shot will go: a beam that follows its target and stands still for the last moment (s). */
	inline double BeamSeconds(int Level) { return std::max(0.8, 1.6 - 0.035 * Level); }
	constexpr double BeamStill = 0.28;

	/** The grenadier throws at whoever hides or stands still, not closer than Near and not further than Far (cm), with a cry before (s). */
	inline double ThrowEvery(int Level) { return std::max(5.0, 10.0 - 0.2 * Level); }
	constexpr double ThrowNear = 550.0, ThrowFar = 1900.0, ThrowRaise = 0.7;
	/** It still throws this long after it has lost sight of somebody (s). */
	constexpr double ThrowRemembers = 5.0;
	/** So much of a grenade reaches the player when another one has thrown it, before the level counts. */
	constexpr double Foe = 0.38;

	/** It throws in a high bow, so that the grenade stays where it comes down: the aim (radians, upwards), */
	constexpr double ThrowBow = 0.84;
	inline double ThrowPitch() { return ThrowBow - TTBlast::Of(TTWeapons::Weapon::Grenade).Lift * 0.017453292519943295; }
	/** and the share of the full strength that brings it over Far and Up (cm). */
	inline double ThrowShare(double Far, double Up)
	{
		const TTBlast::Kind& K = TTBlast::Of(TTWeapons::Weapon::Grenade);
		const double C = std::cos(ThrowBow), Rise = std::max(1.0, Far * std::tan(ThrowBow) - Up);
		return std::min(1.0, std::sqrt(K.Gravity * TTRule::Now().Gravity * Far * Far / (2.0 * C * C * Rise)) / K.Speed);
	}

	/** The shield stops everything that comes from the front, until it breaks. Whoever carries it turns slowly. */
	constexpr double ShieldHalf = 62.0; // degrees to each side
	constexpr double ShieldHealth = 260.0;
	constexpr double ShieldTurn = 0.42;
	/** Does it stop a shot? Looks: where the carrier looks to; From: from it to where the shot comes from (degrees). */
	inline bool Stops(double Looks, double From)
	{
		double Off = std::fmod(From - Looks, 360.0);
		if (Off > 180.0) Off -= 360.0;
		if (Off < -180.0) Off += 360.0;
		return std::abs(Off) <= ShieldHalf;
	}

	/** The medic repairs the worst one that it sees this near (cm): health per second at size 1, from this share of the health on. */
	constexpr double HealNear = 1100.0, HealStands = 320.0, HealRate = 15.0, HealBelow = 0.75;

	// ---- zombies: the same numbers as the machines ----

	constexpr RobberType Screamer = RobberType::Sniper, Spitter = RobberType::Grenadier, Bloater = RobberType::Shield;

	/** The screamer sees somebody, stands still and calls everybody around (s, cm). */
	constexpr double ScreamEvery = 13.0, ScreamSeconds = 1.3, ScreamHeard = 4200.0;
	/** The spitter stays away and spits: every so many seconds, from Near to Far (cm), so fast (cm/s), and whoever stands within Wide of it is hurt. */
	constexpr double SpitEvery = 3.6, SpitNear = 300.0, SpitFar = 1400.0, SpitSpeed = 1250.0, SpitWide = 85.0, SpitDamage = 13.0, SpitGravity = 420.0;
	/** The bloater bursts when it falls: the player and the other zombies are hurt, most in the middle. */
	constexpr double BurstRadius = 430.0, BurstPlayer = 42.0, BurstOthers = 170.0;
	inline double BurstAt(double Most, double Distance) { return Distance >= BurstRadius ? 0.0 : Most * (1.0 - 0.7 * Distance / BurstRadius); }
} // namespace TTKind
