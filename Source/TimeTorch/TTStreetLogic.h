#pragma once
// What hangs in the streets: which shop, which billboard and which poster is where, and the place of each drawing on
// the pictures Textures/T_Signs, T_Posters and T_Icons (Scripts/drawings). Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web.

#include <cstdint>

namespace TTStreet
{
	constexpr int Shops = 18, Boards = 4, Posters = 12;

	/** A part of a picture: left, top, width and height, each from 0 to 1. */
	struct Cell { double U = 0, V = 0, W = 1, H = 1; };

	/** From pixels of a square picture of 2048. One dot at the edges stays out, so that no neighbour shines through. */
	inline Cell Part(double X, double Y, double W, double H) { return {(X + 1) / 2048, (Y + 1) / 2048, (W - 2) / 2048, (H - 2) / 2048}; }
	inline Cell ShopCell(int K) { return Part(K % 2 * 1024, K / 2 * 128, 1024, 128); }
	inline Cell BoardCell(int K) { return Part(K % 2 * 1024, 1152 + K / 2 * 448, 896, 448); }
	inline Cell PosterCell(int K) { return Part(K % 4 * 512, K / 4 * 683, 512, 682); }

	// Icons: 8 x 3 fields for the things by their number, below them 4 wide ones for the weapons, then a row for the goods of the bag and one for the other weapons.
	inline Cell ThingIcon(int Id) { return {Id % 8 / 8.0, Id / 8 / 8.0, 1 / 8.0, 1 / 8.0}; }
	inline Cell WeaponIcon(int K) { return {K % 4 / 4.0, (3 + K / 4 * 2) / 8.0, 1 / 4.0, 1 / 8.0}; }
	inline Cell GoodIcon(int K) { return {K / 8.0, 4 / 8.0, 1 / 8.0, 1 / 8.0}; }

	// House is the number of a house (a hash of its place), Side 0 the front along Y and 1 the one along X, Bay the shop window.
	inline uint32_t Sum(uint32_t House, int Side, int Bay, int A, int B) { return House + static_cast<uint32_t>(Bay * A + Side * B); }

	/** The shop over a window, -1 = no name there: every other window has one. */
	inline int ShopAt(uint32_t House, int Side, int Bay)
	{
		return Sum(House, Side, Bay, 1, 1) % 2 ? -1 : static_cast<int>(Sum(House / 11, Side, Bay, 5, 7) % Shops);
	}
	/** The poster in a window without a name, -1 = none: two of three have one. */
	inline int PosterAt(uint32_t House, int Side, int Bay)
	{
		return ShopAt(House, Side, Bay) >= 0 || Sum(House / 3, Side, Bay, 1, 1) % 3 == 0 ? -1 : static_cast<int>(Sum(House / 5, Side, Bay, 7, 3) % Posters);
	}
	/** The billboard on a roof, -1 = none. Only on low houses, where it can be read from the street. */
	inline int BoardAt(uint32_t House, int Floors) { return Floors > 9 || House / 13 % 5 > 1 ? -1 : static_cast<int>(House / 17 % Boards); }
	/** The side it looks to. */
	inline int BoardSide(uint32_t House) { return static_cast<int>(House / 29 % 2); }
	/** The two posters of a bus stop, Face 0 and 1. */
	inline int StopPoster(uint32_t Stop, int Face) { return static_cast<int>((Stop / 3 + static_cast<uint32_t>(Face * 5)) % Posters); }
}
