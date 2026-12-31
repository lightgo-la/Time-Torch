#pragma once

// Crouching, lying down and cover. Pure C++ rules without engine types; the offline tests compile this file directly.
// Who crouches is smaller, slower and quieter, and is hidden by whatever is as high as a window sill. Behind such a thing
// one stands up only to take aim. Who lies on the ground is hidden by a kerb-high thing already, is hardly noticed from far away and
// holds the weapon still, but only crawls. In the corridors of the maze barriers stand on one side; machines hide behind them as well.

#include "TTMazeLogic.h"

namespace TTCover
{
	// Heights above the feet (cm): what others can see of somebody, and how high the body is.
	constexpr double Marks[2] = {115.0, 160.0}, LowMarks[2] = {62.0, 90.0};
	constexpr double Body = 180.0, LowBody = 118.0;
	/** So much lower is the eye, and the camera. */
	constexpr double Sinks = 50.0;
	/** Shares: of the speed, of the spread of a weapon, and of the distance from which those see the player who do not look for them. */
	constexpr double Speed = 0.55, Steady = 0.7, Seen = 0.65;
	// The same for somebody who lies face down. The body is as high as the engine lets it be, twice the radius of the capsule.
	constexpr double FlatMarks[2] = {24.0, 38.0};
	constexpr double FlatBody = 70.0, FlatSinks = 106.0;
	constexpr double FlatSpeed = 0.26, FlatSteady = 0.5, FlatSeen = 0.38;
	/** Something as high as this hides them (cm). */
	constexpr double FlatLow = 45.0;
	/** From the knees to the ground (s), and how long the button of a pad or a touch screen is held for it. */
	constexpr double FlatSeconds = 0.5, FlatHold = 0.35;
	/** So far the body reaches from its middle, ahead and behind (cm): it moves back or on where a wall is closer. */
	constexpr double FlatLong = 98.0;
	/** One pull of an arm and the other leg (cm). */
	constexpr double FlatPull = 48.0;
	/** Something this close hides who crouches in front of it, when it is higher than Low and lower than High (cm). */
	constexpr double Near = 130.0, Low = 72.0, High = 160.0;
	/** Up and down take this long (s). */
	constexpr double Seconds = 0.18;

	/** Low walls on one side of straight corridors; on the other side one walks past. */
	constexpr double BarrierLong = 130.0, BarrierDeep = 40.0, BarrierHigh = 108.0;
	constexpr int BarrierEvery = 7;
	/** Machines that are hurt run this far to one (cm), when no corner is nearer. */
	constexpr double BarrierNear = 1300.0;

	struct Barrier
	{
		TTMaze::Cell C;
		TTLogic::Vec2 At;
		bool bAlongX; // its long side lies along x, so the corridor runs along y
		/** Where one hides behind it from somebody at From. */
		TTLogic::Vec2 Behind(const TTLogic::Vec2& From) const
		{
			const double Out = BarrierDeep * 0.5 + 42.0;
			return bAlongX ? TTLogic::Vec2(At.X, At.Y + (From.Y > At.Y ? -Out : Out)) : TTLogic::Vec2(At.X + (From.X > At.X ? -Out : Out), At.Y);
		}
		/** The way there for somebody at Me: along the middle of the corridor, past the barrier when they stand on its other side. */
		std::vector<TTLogic::Vec2> WayBehind(const TTMaze::Maze& M, const TTLogic::Vec2& Me, const TTLogic::Vec2& From) const
		{
			const TTLogic::Vec2 To = Behind(From), Middle = TTMaze::CellCenter(M, C);
			std::vector<TTLogic::Vec2> Out;
			if (bAlongX ? (Me.Y > At.Y) != (To.Y > At.Y) : (Me.X > At.X) != (To.X > At.X))
			{
				Out.push_back(Middle);
				Out.push_back(bAlongX ? TTLogic::Vec2(Middle.X, To.Y) : TTLogic::Vec2(To.X, Middle.Y));
			}
			Out.push_back(To);
			return Out;
		}
	};

	/** The same for the same maze. None near the gate and none at the box. */
	inline std::vector<Barrier> Barriers(const TTMaze::Maze& M)
	{
		std::vector<Barrier> Out;
		uint32_t Seed = 2166136261u;
		for (const uint8_t O : M.Open) Seed = (Seed ^ O) * 16777619u;
		TTMaze::Rng R(Seed);
		const double Beside = (TTMaze::CellSize - TTMaze::WallThickness - BarrierLong) * 0.5;
		for (int I = 0; I < M.W; ++I)
			for (int J = 0; J < M.H; ++J)
			{
				const TTMaze::Cell C(I, J);
				const int Open = M.Open[M.Index(C)] & 15;
				if ((Open != 5 && Open != 10) || C == M.Box || std::abs(I - M.Entrance.I) + std::abs(J - M.Entrance.J) < 3) continue;
				if (R.Range(BarrierEvery)) continue;
				const double Side = R.Range(2) ? Beside : -Beside;
				const TTLogic::Vec2 At = TTMaze::CellCenter(M, C);
				const bool bAlongX = Open == 10;
				Out.push_back({C, bAlongX ? TTLogic::Vec2(At.X + Side, At.Y) : TTLogic::Vec2(At.X, At.Y + Side), bAlongX});
			}
		return Out;
	}
} // namespace TTCover
