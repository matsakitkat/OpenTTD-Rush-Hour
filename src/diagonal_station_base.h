/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file diagonal_station_base.h Platforms of rail stations along diagonal (half tile) tracks. */

#ifndef DIAGONAL_STATION_BASE_H
#define DIAGONAL_STATION_BASE_H

#include "tile_type.h"
#include "station_type.h"
#include "track_type.h"
#include "company_type.h"
#include "core/pool_type.hpp"
#include "core/bitmath_func.hpp"

struct DiagonalPlatformIDTag : public PoolIDTraits<uint32_t, 0x1000000, 0xFFFFFFFF> {};
using DiagonalPlatformID = PoolID<DiagonalPlatformIDTag>; ///< Type for the unique identifier of diagonal platforms.

struct DiagonalPlatform;
using DiagonalPlatformPool = Pool<DiagonalPlatform, DiagonalPlatformID, 64>;
extern DiagonalPlatformPool _diagonal_platform_pool;

/** The half tile tracks which can have a diagonal platform. */
static constexpr TrackBits TRACK_BIT_DIAGONAL_PLATFORMS = TRACK_BIT_HORZ | TRACK_BIT_VERT;

/**
 * Platforms of a station along the half tile tracks of a plain rail tile.
 * The rail tile is not changed: trains use the track like any other diagonal track, and stop at the platforms.
 * A half tile piece is half the length of a straight tile (8 length units of a train).
 * The platform of a piece lies on both sides of its track, the station sign and benches stand on it.
 */
struct DiagonalPlatform : DiagonalPlatformPool::PoolItem<&_diagonal_platform_pool> {
	TileIndex tile = INVALID_TILE;            ///< The rail tile.
	StationID station = StationID::Invalid(); ///< The station the platforms belong to.
	uint8_t tracks = 0;                       ///< TrackBits of the half tile tracks with a platform.
	bool roof = false;                        ///< Whether the platforms have a roof.
	Owner owner = INVALID_OWNER;              ///< Owner (for the infrastructure counts).

	DiagonalPlatform(DiagonalPlatformID index) : PoolItemBase(index) {}
	DiagonalPlatform(DiagonalPlatformID index, TileIndex tile, StationID station, TrackBits tracks, bool roof, Owner owner) :
		PoolItemBase(index), tile(tile), station(station), tracks(static_cast<uint8_t>(tracks)), roof(roof), owner(owner)
	{
		this->UpdateIndexes();
	}
	~DiagonalPlatform();

	inline TrackBits GetTracks() const { return static_cast<TrackBits>(this->tracks); }

	void UpdateIndexes();

	static DiagonalPlatform *GetByTile(TileIndex tile);
	static bool StationHasPlatforms(StationID station);
	static void PreCleanPool();
};

/** Is a track one which can have a diagonal platform? */
inline bool IsDiagonalPlatformTrack(Track track)
{
	return track == TRACK_UPPER || track == TRACK_LOWER || track == TRACK_LEFT || track == TRACK_RIGHT;
}

/** Station tiles counted in the company infrastructure for diagonal platforms: one per half tile piece. */
inline uint GetDiagonalPlatformInfrastructure(const DiagonalPlatform *dp) { return CountBits(dp->tracks); }

StationID GetDiagonalPlatformStation(TileIndex tile, Track track);
bool FollowDiagonalLine(TileIndex &tile, Trackdir &td);
bool FollowSingleRailTrack(TileIndex &tile, Trackdir &td);
uint GetDiagonalPlatformRunLength(TileIndex tile, Trackdir td, StationID station, uint *before = nullptr);
bool IsDiagonalPlatformRunEnd(TileIndex tile, Trackdir td, StationID station = StationID::Invalid());
void UpdateDiagonalPlatformInfrastructure(Owner owner, int pieces);
void RemoveDiagonalPlatformTracks(TileIndex tile, TrackBits tracks);
const DiagonalPlatform *FindDiagonalPlatformAt(int x, int y);
uint GetPlatformChainLengthAhead(TileIndex tile, Trackdir td, StationID station);

/** Order of the sprites of one piece in diagonal_stations.grf, see diagonal_station_sprites/tools/make_grf.py. */
enum DiagonalStationSprite : uint8_t {
	DSS_PLATFORM_OUTER,
	DSS_PLATFORM_INNER,
	DSS_DECO_OUTER,
	DSS_DECO_INNER,
	DSS_ROOF_OUTER,
	DSS_ROOF_INNER,
	DSS_ROOF_ISLAND,
	DSS_GLASS_OUTER,
	DSS_GLASS_INNER,
	DSS_GLASS_ISLAND,
	DSS_END_OUTER,     ///< Front face at the near end of the platform run (screen-vertical pieces).
	DSS_END_INNER,
	DSS_COUNT,
};

#endif /* DIAGONAL_STATION_BASE_H */
