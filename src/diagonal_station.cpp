/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file diagonal_station.cpp Pool, tile index and track walking of diagonal platforms. */

#include "stdafx.h"
#include "diagonal_station_base.h"
#include "map_func.h"
#include "rail_map.h"
#include "station_map.h"
#include "track_func.h"
#include "company_base.h"
#include "company_gui.h"
#include "core/pool_func.hpp"
#include "3rdparty/robin_hood/robin_hood.h"

#include "safeguards.h"

DiagonalPlatformPool _diagonal_platform_pool("DiagonalPlatform");
INSTANTIATE_POOL_METHODS(DiagonalPlatform)

/** Tiles with diagonal platforms. */
static robin_hood::unordered_map<TileIndex, DiagonalPlatformID> _diagonal_platform_tile_index;

DiagonalPlatform::~DiagonalPlatform()
{
	if (CleaningPool()) return;
	auto it = _diagonal_platform_tile_index.find(this->tile);
	if (it != _diagonal_platform_tile_index.end() && it->second == this->index) _diagonal_platform_tile_index.erase(it);
}

/** Add the tile to the tile index. */
void DiagonalPlatform::UpdateIndexes()
{
	_diagonal_platform_tile_index[this->tile] = this->index;
}

/**
 * Get the diagonal platforms of a tile.
 * @param tile Any tile.
 * @return The platforms, or nullptr if there are none.
 */
DiagonalPlatform *DiagonalPlatform::GetByTile(TileIndex tile)
{
	if (_diagonal_platform_tile_index.empty()) return nullptr;
	auto it = _diagonal_platform_tile_index.find(tile);
	if (it == _diagonal_platform_tile_index.end()) return nullptr;
	return DiagonalPlatform::Get(it->second);
}

/**
 * Does a station have diagonal platforms?
 * @param station The station.
 */
bool DiagonalPlatform::StationHasPlatforms(StationID station)
{
	for (const DiagonalPlatform *dp : DiagonalPlatform::Iterate()) {
		if (dp->station == station) return true;
	}
	return false;
}

/** Diagonal platform pool is about to be cleaned. */
void DiagonalPlatform::PreCleanPool()
{
	_diagonal_platform_tile_index.clear();
}

/**
 * Get the station of the diagonal platform along a track.
 * @param tile Any tile.
 * @param track The track.
 * @return The station, or StationID::Invalid() if there is no diagonal platform along this track.
 */
StationID GetDiagonalPlatformStation(TileIndex tile, Track track)
{
	if (!IsDiagonalPlatformTrack(track)) return StationID::Invalid();
	const DiagonalPlatform *dp = DiagonalPlatform::GetByTile(tile);
	if (dp == nullptr || !HasBit(dp->tracks, track)) return StationID::Invalid();
	if (!IsPlainRailTile(tile) || !HasTrack(tile, track)) return StationID::Invalid();
	return dp->station;
}

/**
 * Move to the next piece of a straight diagonal line of half tile tracks.
 * @param[in,out] tile The tile of the piece.
 * @param[in,out] td The trackdir of the piece, a half tile track.
 * @return True if the line continues on a plain rail tile.
 */
bool FollowDiagonalLine(TileIndex &tile, Trackdir &td)
{
	const DiagDirection exitdir = TrackdirToExitdir(td);
	const TileIndex next = TileAddByDiagDir(tile, exitdir);
	if (!IsValidTile(next) || !IsPlainRailTile(next)) return false;

	/* The line continues in the same direction, on the opposite half tile track of the next tile */
	const Direction dir = TrackdirToDirection(td);
	TrackdirBits bits = TrackBitsToTrackdirBits(GetTrackBits(next)) & DiagdirReachesTrackdirs(exitdir);
	while (bits != TRACKDIR_BIT_NONE) {
		const Trackdir t = RemoveFirstTrackdir(&bits);
		if (TrackdirToDirection(t) == dir) {
			tile = next;
			td = t;
			return true;
		}
	}
	return false;
}

/**
 * Move to the next piece of track, if the track doesn't branch.
 * Straight diagonal lines are followed through junctions.
 * @param[in,out] tile The tile.
 * @param[in,out] td The trackdir.
 * @return True if there is a single next piece on a plain rail tile.
 */
bool FollowSingleRailTrack(TileIndex &tile, Trackdir &td)
{
	if (IsDiagonalPlatformTrack(TrackdirToTrack(td)) && FollowDiagonalLine(tile, td)) return true;

	const DiagDirection exitdir = TrackdirToExitdir(td);
	const TileIndex next = TileAddByDiagDir(tile, exitdir);
	if (!IsValidTile(next) || !IsPlainRailTile(next)) return false;
	TrackdirBits bits = TrackBitsToTrackdirBits(GetTrackBits(next)) & DiagdirReachesTrackdirs(exitdir);
	if (bits == TRACKDIR_BIT_NONE || KillFirstBit(bits) != TRACKDIR_BIT_NONE) return false;
	tile = next;
	td = FindFirstTrackdir(bits);
	return true;
}

/**
 * Get the length of the run of consecutive diagonal platform pieces of a station which contains a piece.
 * @param tile The tile of the piece.
 * @param td The trackdir of the piece, the direction of travel.
 * @param station The station.
 * @param[out] before If not nullptr, the number of pieces of the run behind the piece.
 * @return The number of pieces of the run, 0 if the piece has no platform of the station.
 */
uint GetDiagonalPlatformRunLength(TileIndex tile, Trackdir td, StationID station, uint *before)
{
	static constexpr uint MAX_RUN = 128;
	if (GetDiagonalPlatformStation(tile, TrackdirToTrack(td)) != station) {
		if (before != nullptr) *before = 0;
		return 0;
	}

	uint behind = 0;
	TileIndex t = tile;
	Trackdir d = ReverseTrackdir(td);
	while (behind < MAX_RUN && FollowDiagonalLine(t, d) && GetDiagonalPlatformStation(t, TrackdirToTrack(d)) == station) behind++;

	uint ahead = 0;
	t = tile;
	d = td;
	while (ahead < MAX_RUN && FollowDiagonalLine(t, d) && GetDiagonalPlatformStation(t, TrackdirToTrack(d)) == station) ahead++;

	if (before != nullptr) *before = behind;
	return behind + 1 + ahead;
}

/**
 * Is a piece the last piece of a run of diagonal platform pieces, in the direction of travel?
 * @param tile The tile of the piece.
 * @param td The trackdir of the piece.
 * @param station The station, or StationID::Invalid() for the station of the piece.
 * @return True if the piece has a platform (of the station) and the next piece hasn't.
 */
bool IsDiagonalPlatformRunEnd(TileIndex tile, Trackdir td, StationID station)
{
	const StationID here = GetDiagonalPlatformStation(tile, TrackdirToTrack(td));
	if (here == StationID::Invalid()) return false;
	if (station != StationID::Invalid() && here != station) return false;

	TileIndex t = tile;
	Trackdir d = td;
	if (!FollowDiagonalLine(t, d)) return true;
	return GetDiagonalPlatformStation(t, TrackdirToTrack(d)) != here;
}

/**
 * Change the infrastructure counts of a company for diagonal platforms.
 * @param owner The company.
 * @param pieces Change of the number of platform pieces.
 */
void UpdateDiagonalPlatformInfrastructure(Owner owner, int pieces)
{
	Company *c = Company::GetIfValid(owner);
	if (c == nullptr) return;
	c->infrastructure.station += pieces;
	DirtyCompanyInfrastructureWindows(owner);
}

/**
 * Find the diagonal platform drawn at a point of the map. A platform reaches into the neighbouring tiles
 * of its rail tile (each piece owns the platform between the cuts at the ends of its track), so they are searched too.
 * @param x World x coordinate (TILE_SIZE units per tile).
 * @param y World y coordinate.
 * @return The platforms, or nullptr.
 */
const DiagonalPlatform *FindDiagonalPlatformAt(int x, int y)
{
	if (_diagonal_platform_tile_index.empty()) return nullptr;

	/* Geometry of the pieces: across coordinate c = kx x + ky y with the track at c0, along coordinate a = ax x + ay y
	 * owned in [a0, a0 + 16), all in tile-local units. */
	struct PieceGeometry { Track track; int kx, ky, c0, ax, ay, a0; };
	static const PieceGeometry pieces[] = {
		{ TRACK_UPPER,  1,  1,  8, 1, -1, -8 },
		{ TRACK_LOWER,  1,  1, 24, 1, -1, -8 },
		{ TRACK_LEFT,   1, -1,  8, 1,  1,  8 },
		{ TRACK_RIGHT, -1,  1,  8, 1,  1,  8 },
	};
	static constexpr int MAX_ACROSS = 13; // 9 units from the track, times sqrt(2)

	const int tx = x / (int)TILE_SIZE;
	const int ty = y / (int)TILE_SIZE;
	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			if (tx + dx < 0 || ty + dy < 0 || tx + dx >= (int)Map::SizeX() || ty + dy >= (int)Map::SizeY()) continue;
			const TileIndex tile = TileXY(tx + dx, ty + dy);
			const DiagonalPlatform *dp = DiagonalPlatform::GetByTile(tile);
			if (dp == nullptr) continue;
			const int lx = x - (tx + dx) * (int)TILE_SIZE;
			const int ly = y - (ty + dy) * (int)TILE_SIZE;
			for (const PieceGeometry &g : pieces) {
				if (!HasBit(dp->tracks, g.track)) continue;
				const int c = g.kx * lx + g.ky * ly - g.c0;
				const int a = g.ax * lx + g.ay * ly;
				if (abs(c) <= MAX_ACROSS && a >= g.a0 && a < g.a0 + 16) return dp;
			}
		}
	}
	return nullptr;
}

/**
 * Move to the next piece of a platform made of straight station tiles and diagonal platform pieces of one station.
 * Diagonal pieces continue a straight diagonal line, or join a straight station tile with a 45 degree bend.
 * @param[in,out] tile The tile of the piece.
 * @param[in,out] td The trackdir of the piece.
 * @param station The station.
 * @param[out] length Length of the next piece in train length units.
 * @return True if the platform continues.
 */
static bool NextPlatformPiece(TileIndex &tile, Trackdir &td, StationID station, int &length)
{
	const DiagDirection exitdir = TrackdirToExitdir(td);
	const TileIndex next = TileAddByDiagDir(tile, exitdir);
	if (!IsValidTile(next)) return false;

	if (IsRailStationTile(next)) {
		if (GetStationIndex(next) != station || GetRailStationAxis(next) != DiagDirToAxis(exitdir)) return false;
		tile = next;
		td = DiagDirToDiagTrackdir(exitdir);
		length = TILE_SIZE;
		return true;
	}

	if (!IsPlainRailTile(next)) return false;
	const bool from_diagonal_piece = IsDiagonalPlatformTrack(TrackdirToTrack(td));
	TrackdirBits bits = TrackBitsToTrackdirBits(GetTrackBits(next)) & DiagdirReachesTrackdirs(exitdir);
	Trackdir found = INVALID_TRACKDIR;
	while (bits != TRACKDIR_BIT_NONE) {
		const Trackdir t = RemoveFirstTrackdir(&bits);
		if (GetDiagonalPlatformStation(next, TrackdirToTrack(t)) != station) continue;
		if (from_diagonal_piece && TrackdirToDirection(t) != TrackdirToDirection(td)) continue;
		if (found != INVALID_TRACKDIR) return false; // ambiguous
		found = t;
	}
	if (found == INVALID_TRACKDIR) return false;
	tile = next;
	td = found;
	length = TILE_SIZE / 2;
	return true;
}

/**
 * Get the length of the platform ahead of a piece, along the straight station tiles and diagonal platform pieces
 * of a station which join it.
 * @param tile The tile of the piece (a rail station tile or a diagonal platform piece).
 * @param td The trackdir of the piece, the direction to measure in.
 * @param station The station.
 * @return The length ahead of the piece, not counting the piece itself, in train length units (a tile is TILE_SIZE).
 */
uint GetPlatformChainLengthAhead(TileIndex tile, Trackdir td, StationID station)
{
	uint units = 0;
	int length;
	for (uint i = 0; i < 512 && NextPlatformPiece(tile, td, station, length); i++) units += length;
	return units;
}
