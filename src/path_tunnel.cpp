/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file path_tunnel.cpp Route finding and helper functions for path (non-straight) tunnels. */

#include "stdafx.h"
#include "path_tunnel.h"
#include "tunnel_base.h"
#include "path_bridge_base.h"
#include "underground_station_base.h"
#include "bridge_map.h"
#include "rail_map.h"
#include "road_map.h"
#include "water_map.h"
#include "tunnelbridge_map.h"
#include "tunnelbridge.h"
#include "map_func.h"
#include "tile_map.h"
#include "slope_func.h"
#include "cheat_type.h"
#include "settings_type.h"
#include "viewport_func.h"
#include "3rdparty/robin_hood/robin_hood.h"

#include "table/strings.h"

#include <queue>

#include "safeguards.h"

static constexpr int PATH_TUNNEL_STRAIGHT_COST = 16;  ///< Cost of a straight piece (one tile).
static constexpr int PATH_TUNNEL_CORNER_COST = 11;    ///< Cost of a 45 degree corner piece (half a tile diagonally).
static constexpr int PATH_TUNNEL_TURN_COST = 4;       ///< Extra cost of each 45 degree heading change.
static constexpr int PATH_TUNNEL_CLOSE_TURN_COST = 10; ///< Extra cost per missing piece between two heading changes.
static constexpr uint8_t PATH_TUNNEL_SMOOTH_GAP = 3;  ///< Number of pieces between two heading changes, below which they are penalised.
static constexpr uint PATH_TUNNEL_MAX_NODES = 1 << 20; ///< Limit of search nodes, to bound the effort of the search.
static constexpr int PATH_TUNNEL_HEIGHT_COST = 12;    ///< Extra cost of each change of the height of a tunnel route.
static constexpr uint8_t PATH_TUNNEL_RAMP_GAP = 2;    ///< Number of pieces between two height changes of a tunnel route.
static constexpr int PATH_TUNNEL_MAX_DIP = 2;         ///< Maximum number of levels a tunnel route goes below (or above) its portals.

/**
 * Get the heading of a track-like piece of a path tunnel route.
 * @param dir_in Direction of travel when entering the tile.
 * @param dir_out Direction of travel when leaving the tile.
 * @return Heading: the entry direction for a straight piece, a diagonal (N, E, S, W) for a corner piece.
 */
Direction GetPathTunnelPieceHeading(DiagDirection dir_in, DiagDirection dir_out)
{
	if (dir_in == dir_out) return DiagDirToDir(dir_in);
	/* Vector from the middle of the entry edge to the middle of the exit edge, in half tiles */
	const TileIndexDiffC a = TileIndexDiffCByDiagDir(dir_in);
	const TileIndexDiffC b = TileIndexDiffCByDiagDir(dir_out);
	const int dx = a.x + b.x, dy = a.y + b.y;
	if (dx < 0 && dy < 0) return Direction::N;
	if (dx < 0 && dy > 0) return Direction::E;
	if (dx > 0 && dy > 0) return Direction::S;
	return Direction::W;
}

/**
 * Get the neighbouring tile in the given direction, without wrapping around the map edges.
 * @param tile The tile.
 * @param dir The direction.
 * @return The neighbouring tile, or INVALID_TILE if it would be outside the map.
 */
static TileIndex PathTunnelNeighbour(TileIndex tile, DiagDirection dir)
{
	const TileIndexDiffC offset = TileIndexDiffCByDiagDir(dir);
	return TileAddWrap(tile, offset.x, offset.y);
}

/**
 * Check whether an inclined tile is suitable as path tunnel portal.
 * @param tile The tile.
 * @param[out] dir Direction into the tunnel.
 * @param[out] z Height of the tunnel.
 * @return True if suitable.
 */
static bool GetPathTunnelPortalInfo(TileIndex tile, DiagDirection &dir, int &z)
{
	if (!IsValidTile(tile)) return false;

	/* A free connection box of an underground station works like a portal at the height of the station */
	const UndergroundBox box = GetUndergroundBoxAt(tile);
	if (box.IsValid()) {
		const UndergroundStation *us = box.GetStation();
		if (us->GetLink(box.platform, box.south_end) != UndergroundLinkID::Invalid()) return false;
		dir = box.GetDirection();
		z = us->height;
		return true;
	}

	auto [tileh, tile_z] = GetTileSlopeZ(tile);
	dir = GetInclinedSlopeDirection(tileh);
	z = tile_z;
	return dir != DiagDirection::Invalid;
}

/** A possible start of a path route: the direction into the tunnel/bridge at the start tile. */
struct PathSearchStart {
	DiagDirection dir; ///< Direction into the tunnel/bridge.
	TileIndex first;   ///< First middle tile.
};

/** A possible end of a path route: the direction into the tunnel/bridge at the end tile. */
struct PathSearchEnd {
	DiagDirection dir; ///< Direction into the tunnel/bridge at the end tile (i.e. away from the route).
	TileIndex last;    ///< Last middle tile.
};

/**
 * A* search over track-like pieces between two ends of a tunnel or bridge.
 * The route is a chain of edge-adjacent tiles. Each tile is read like a piece of track: a straight piece when
 * the route leaves through the opposite edge, a 45 degree corner piece (like the upper/lower/left/right track
 * pieces) when it leaves through an adjacent edge. A run of corner pieces is a diagonal stretch.
 * To keep the curve smooth:
 *  - the heading may only change by 45 degrees between two pieces (no sharp 90 degree bends),
 *  - heading changes that follow each other closely are penalised, so turns are spread out along diagonals.
 * The search is deterministic, i.e. it only depends on the map state, so it can be used in commands.
 * @return True if a route was found.
 */
template <typename TileOk>
static bool SearchPathRoute(TileIndex end_tile, const std::vector<PathSearchStart> &starts, const std::vector<PathSearchEnd> &ends,
		TileOk tile_ok, uint max_length, int base_height, int max_dip, PathTunnelRouteResult &result)
{
	struct Node {
		TileIndex tile;
		DiagDirection dir_in; ///< Direction of travel when entering the tile.
		Direction heading;    ///< Heading of the previous piece.
		uint8_t gap;          ///< Number of pieces since the last heading change, capped.
		uint8_t height;       ///< Height of the route at this tile.
		uint8_t hgap;         ///< Number of pieces since the last height change, capped.
		int g;                ///< Cost so far, excluding this tile's piece.
		uint length;          ///< Number of tiles so far, including this one.
		int parent;           ///< Index of parent node, -1 for the first node.
		bool terminal;        ///< The route is complete up to and including the end tile.
	};
	struct OpenItem {
		int f;
		uint64_t key;
		int node;

		/* Deterministic ordering: lowest f first, then lowest state key. */
		bool operator<(const OpenItem &other) const
		{
			if (this->f != other.f) return this->f > other.f;
			return this->key > other.key;
		}
	};

	std::vector<Node> nodes;
	std::priority_queue<OpenItem> open;
	robin_hood::unordered_map<uint64_t, int> best_g;

	auto state_key = [&](TileIndex t, DiagDirection d, Direction h, uint8_t gap, uint8_t height, uint8_t hgap) -> uint64_t {
		return (static_cast<uint64_t>(t.base()) << 16) | (static_cast<uint64_t>(to_underlying(d)) << 14) | (static_cast<uint64_t>(to_underlying(h)) << 11) |
				(static_cast<uint64_t>(gap) << 8) | (static_cast<uint64_t>(height - base_height + 4) << 4) | hgap;
	};
	/* Lower bound of the cost to an end: diagonal stretches cost a corner per tile, the remainder in one direction straight pieces. */
	auto heuristic = [&](TileIndex t, uint8_t height) -> int {
		int best = INT_MAX;
		for (const PathSearchEnd &e : ends) {
			const int dx = Delta(TileX(t), TileX(e.last)), dy = Delta(TileY(t), TileY(e.last));
			best = std::min(best, PATH_TUNNEL_CORNER_COST * (dx + dy) + (PATH_TUNNEL_STRAIGHT_COST - PATH_TUNNEL_CORNER_COST) * std::abs(dx - dy));
		}
		return best + PATH_TUNNEL_HEIGHT_COST * std::abs(height - base_height);
	};
	auto distance_to_end = [&](TileIndex t) -> uint {
		uint best = UINT_MAX;
		for (const PathSearchEnd &e : ends) best = std::min(best, DistanceManhattan(t, e.last));
		return best;
	};
	/* Penalty for changing from one heading to another, or -1 when not allowed. */
	auto turn_penalty = [](Direction from, Direction to, uint8_t gap) -> int {
		const DirDiff diff = DirDifference(from, to);
		if (diff == DirDiff::Same) return 0;
		if (diff != DirDiff::Left45 && diff != DirDiff::Right45) return -1;
		return PATH_TUNNEL_TURN_COST + PATH_TUNNEL_CLOSE_TURN_COST * std::max<int>(0, PATH_TUNNEL_SMOOTH_GAP - gap);
	};

	const uint8_t base = static_cast<uint8_t>(base_height);
	for (const PathSearchStart &st : starts) {
		if (!tile_ok(st.first, base)) continue;
		const uint64_t key = state_key(st.first, st.dir, DiagDirToDir(st.dir), PATH_TUNNEL_SMOOTH_GAP, base, 0);
		if (best_g.find(key) != best_g.end()) continue;
		nodes.push_back({ st.first, st.dir, DiagDirToDir(st.dir), PATH_TUNNEL_SMOOTH_GAP, base, 0, 0, 1, -1, false });
		best_g[key] = 0;
		open.push({ heuristic(st.first, base), key, static_cast<int>(nodes.size() - 1) });
	}

	int goal = -1;
	DiagDirection goal_dir = DiagDirection::Invalid;
	while (!open.empty()) {
		const OpenItem item = open.top();
		open.pop();

		const Node cur = nodes[item.node];
		if (cur.terminal) {
			goal = cur.parent;
			goal_dir = ReverseDiagDir(cur.dir_in);
			break;
		}
		if (best_g[item.key] < cur.g) continue; // Outdated entry

		if (nodes.size() >= PATH_TUNNEL_MAX_NODES) break;

		for (DiagDirection d : { cur.dir_in, ChangeDiagDir(cur.dir_in, DiagDirDiff::Left90), ChangeDiagDir(cur.dir_in, DiagDirDiff::Right90) }) {
			const Direction heading = GetPathTunnelPieceHeading(cur.dir_in, d);
			const int penalty = turn_penalty(cur.heading, heading, cur.gap);
			if (penalty < 0) continue;
			const uint8_t gap = (heading != cur.heading) ? 0 : static_cast<uint8_t>(std::min<int>(cur.gap + 1, PATH_TUNNEL_SMOOTH_GAP));
			const int g = cur.g + (d == cur.dir_in ? PATH_TUNNEL_STRAIGHT_COST : PATH_TUNNEL_CORNER_COST) + penalty;

			/* Leave into the end tile, which is a straight piece at the base height. */
			bool is_end_move = false;
			for (const PathSearchEnd &e : ends) {
				if (cur.tile != e.last || d != ReverseDiagDir(e.dir)) continue;
				is_end_move = true;
				if (cur.height != base) continue;
				const int final_penalty = turn_penalty(heading, DiagDirToDir(d), gap);
				if (final_penalty < 0) continue;
				nodes.push_back({ end_tile, d, DiagDirToDir(d), 0, base, 0, g + final_penalty, cur.length, item.node, true });
				open.push({ g + final_penalty, UINT64_MAX, static_cast<int>(nodes.size() - 1) });
			}
			if (is_end_move) continue;

			const TileIndex next = PathTunnelNeighbour(cur.tile, d);
			if (next == INVALID_TILE) continue;

			const uint length = cur.length + 1;
			/* Prune states which can't reach the end within the maximum length. */
			if (length + distance_to_end(next) > max_length) continue;

			/* The route may go down or up one level on a straight piece, some distance after the previous change, to pass other tunnels. */
			for (int dh : { 0, -1, 1 }) {
				if (dh != 0 && (max_dip == 0 || d != cur.dir_in || cur.hgap < PATH_TUNNEL_RAMP_GAP)) continue;
				const int nh = cur.height + dh;
				if (nh < 0 || nh > 255 || std::abs(nh - base_height) > max_dip) continue;
				if (!tile_ok(next, static_cast<uint8_t>(nh))) continue;
				const uint8_t hgap = (dh != 0) ? 0 : static_cast<uint8_t>(std::min<int>(cur.hgap + 1, PATH_TUNNEL_RAMP_GAP));
				const int ng = g + (dh != 0 ? PATH_TUNNEL_HEIGHT_COST : 0);

				const uint64_t key = state_key(next, d, heading, gap, static_cast<uint8_t>(nh), hgap);
				auto it = best_g.find(key);
				if (it != best_g.end() && it->second <= ng) continue;
				best_g[key] = ng;

				nodes.push_back({ next, d, heading, gap, static_cast<uint8_t>(nh), hgap, ng, length, item.node, false });
				open.push({ ng + heuristic(next, static_cast<uint8_t>(nh)), key, static_cast<int>(nodes.size() - 1) });
			}
		}
	}

	if (goal < 0) return false;

	int root = goal;
	for (int n = goal; n >= 0; n = nodes[n].parent) {
		result.path.push_back(nodes[n].tile);
		result.heights.push_back(nodes[n].height);
		root = n;
	}
	std::reverse(result.path.begin(), result.path.end());
	std::reverse(result.heights.begin(), result.heights.end());
	result.start_dir = nodes[root].dir_in;
	result.end_dir = goal_dir;
	return true;
}

/**
 * Find an underground route between two tunnel portals.
 * The route is deterministic, i.e. it only depends on the map state, so it can be computed in a command.
 * @param start_tile Inclined tile of the tunnel entrance.
 * @param end_tile Inclined tile of the tunnel exit.
 * @return The result. On success, the path contains at least one tile.
 */
PathTunnelRouteResult FindPathTunnelRoute(TileIndex start_tile, TileIndex end_tile)
{
	PathTunnelRouteResult result;

	int start_z, end_z;
	if (!GetPathTunnelPortalInfo(start_tile, result.start_dir, start_z)) {
		result.error = STR_ERROR_SITE_UNSUITABLE_FOR_TUNNEL;
		result.error_tile = start_tile;
		return result;
	}
	if (!GetPathTunnelPortalInfo(end_tile, result.end_dir, end_z)) {
		result.error = STR_ERROR_PATH_TUNNEL_EXIT_UNSUITABLE;
		result.error_tile = end_tile;
		return result;
	}
	if (start_tile == end_tile) {
		result.error = STR_ERROR_PATH_TUNNEL_EXIT_UNSUITABLE;
		result.error_tile = end_tile;
		return result;
	}
	if (start_z != end_z) {
		result.error = STR_ERROR_PATH_TUNNEL_DIFFERENT_HEIGHT;
		result.error_tile = end_tile;
		return result;
	}
	result.height = start_z;
	const int height = start_z;

	/* A tile can be part of the underground route, when the ground is above the tunnel everywhere
	 * and no other tunnel at the same height occupies it. */
	auto tile_ok = [&](TileIndex t, uint8_t z) -> bool {
		if (t == INVALID_TILE || !IsValidTile(t)) return false;
		if (TileX(t) == 0 || TileY(t) == 0) return false; // Keep away from the map edges, so that neighbours never wrap
		if (t == start_tile || t == end_tile) return false;
		if (GetTileZ(t) <= z) return false;
		if (!_cheats.crossing_tunnels.value && IsTunnelInWay(t, z)) return false;
		return true;
	};

	const TileIndex first = PathTunnelNeighbour(start_tile, result.start_dir);
	const TileIndex last = PathTunnelNeighbour(end_tile, result.end_dir);

	/* An underground station box right next to the other end: connected without tunnel tiles in between */
	if (first == end_tile && last == start_tile && (GetUndergroundBoxAt(start_tile).IsValid() || GetUndergroundBoxAt(end_tile).IsValid())) {
		return result;
	}

	if (!tile_ok(first, height)) {
		result.error = STR_ERROR_PATH_TUNNEL_NO_ROUTE;
		result.error_tile = first;
		return result;
	}
	if (!tile_ok(last, height)) {
		result.error = STR_ERROR_PATH_TUNNEL_NO_ROUTE;
		result.error_tile = last;
		return result;
	}

	const uint max_length = _settings_game.construction.max_tunnel_length;
	if (DistanceManhattan(first, last) + 1 > max_length) {
		result.error = STR_ERROR_TUNNEL_TOO_LONG;
		result.error_tile = end_tile;
		return result;
	}

	if (!SearchPathRoute(end_tile, { { result.start_dir, first } }, { { result.end_dir, last } }, tile_ok, max_length, height, PATH_TUNNEL_MAX_DIP, result)) {
		result.error = STR_ERROR_PATH_TUNNEL_NO_ROUTE;
		result.error_tile = end_tile;
	}
	return result;
}

/**
 * Find a route for a path bridge between two bridge heads.
 * Heads on flat land can be entered from any side, heads on slopes only from the side which suits the slope.
 * @param start_tile Tile of one bridge head.
 * @param end_tile Tile of the other bridge head.
 * @return The result. On success, the path contains at least one tile and height is the height of the heads.
 */
PathTunnelRouteResult FindPathBridgeRoute(TileIndex start_tile, TileIndex end_tile)
{
	PathTunnelRouteResult result;

	for (TileIndex t : { start_tile, end_tile }) {
		if (!IsValidTile(t) || TileX(t) == 0 || TileY(t) == 0) {
			result.error = STR_ERROR_TOO_CLOSE_TO_EDGE_OF_MAP;
			result.error_tile = t;
			return result;
		}
	}
	if (start_tile == end_tile) {
		result.error = STR_ERROR_CAN_T_START_AND_END_ON;
		result.error_tile = end_tile;
		return result;
	}

	/* Possible directions into the bridge at both heads, with the resulting height of the head.
	 * A sloped head has its natural direction without foundation (the bridge leaves the slope downhill, at the
	 * height of the top of the slope), and other directions with a levelling foundation (one level higher). */
	struct HeadOption {
		DiagDirection dir;
		int z;
		bool foundation;
	};
	std::vector<HeadOption> start_options, end_options;
	for (DiagDirection d : { DiagDirection::NE, DiagDirection::SE, DiagDirection::SW, DiagDirection::NW }) {
		HeadOption o{ d, 0, false };
		if (GetPathBridgeHeadZ(start_tile, d, o.z, o.foundation)) start_options.push_back(o);
		if (GetPathBridgeHeadZ(end_tile, d, o.z, o.foundation)) end_options.push_back(o);
	}
	if (start_options.empty()) {
		result.error = STR_ERROR_LAND_SLOPED_IN_WRONG_DIRECTION;
		result.error_tile = start_tile;
		return result;
	}
	if (end_options.empty()) {
		result.error = STR_ERROR_LAND_SLOPED_IN_WRONG_DIRECTION;
		result.error_tile = end_tile;
		return result;
	}

	/* Both heads must have the same height. Choose the height at which most heads can be built without
	 * foundation, so slopes are used the way they are (slope to slope, slope to flat land, flat to flat). */
	auto has_option = [](const std::vector<HeadOption> &options, int z, bool without_foundation) -> bool {
		for (const HeadOption &o : options) {
			if (o.z == z && (!without_foundation || !o.foundation)) return true;
		}
		return false;
	};
	int z = -1;
	int best_score = -1;
	for (const HeadOption &so : start_options) {
		if (!has_option(end_options, so.z, false)) continue;
		const int score = (has_option(start_options, so.z, true) ? 1 : 0) + (has_option(end_options, so.z, true) ? 1 : 0);
		if (score > best_score || (score == best_score && so.z < z)) {
			best_score = score;
			z = so.z;
		}
	}
	if (z < 0) {
		result.error = STR_ERROR_BRIDGEHEADS_NOT_SAME_HEIGHT;
		result.error_tile = end_tile;
		return result;
	}

	/* At each head, use the directions without foundation if there are any at this height. */
	auto select_dirs = [&](const std::vector<HeadOption> &options) -> std::vector<DiagDirection> {
		const bool natural = has_option(options, z, true);
		std::vector<DiagDirection> dirs;
		for (const HeadOption &o : options) {
			if (o.z == z && (!natural || !o.foundation)) dirs.push_back(o.dir);
		}
		return dirs;
	};
	const std::vector<DiagDirection> start_dirs = select_dirs(start_options);
	const std::vector<DiagDirection> end_dirs = select_dirs(end_options);
	result.height = z;

	/* A tile can be below the bridge, when the bridge is high enough above it, there is no other bridge,
	 * and the tile is something that may be below a bridge without being cleared (trees are cleared). */
	auto tile_ok = [&](TileIndex t, uint8_t) -> bool {
		if (t == INVALID_TILE || !IsValidTile(t)) return false;
		if (TileX(t) == 0 || TileY(t) == 0) return false; // Keep away from the map edges, so that neighbours never wrap
		if (t == start_tile || t == end_tile) return false;
		if (GetTileMaxZ(t) > z) return false;
		if (z >= GetTileZ(t) + _settings_game.construction.max_bridge_height) return false;
		if (IsBridgeAbove(t)) return false;
		switch (GetTileType(t)) {
			case TileType::Clear:
			case TileType::Trees:
				return true;
			case TileType::Water:
				return (IsWater(t) || IsCoast(t)) && !IsLock(t) && !IsShipDepot(t);
			case TileType::Railway:
				return IsPlainRail(t);
			case TileType::Road:
				return !IsRoadDepot(t);
			default:
				return false;
		}
	};

	std::vector<PathSearchStart> starts;
	std::vector<PathSearchEnd> ends;
	for (DiagDirection d : start_dirs) {
		TileIndex first = PathTunnelNeighbour(start_tile, d);
		if (first != INVALID_TILE) starts.push_back({ d, first });
	}
	for (DiagDirection d : end_dirs) {
		TileIndex last = PathTunnelNeighbour(end_tile, d);
		if (last != INVALID_TILE) ends.push_back({ d, last });
	}

	const uint max_length = _settings_game.construction.max_bridge_length;
	if (!SearchPathRoute(end_tile, starts, ends, tile_ok, max_length, z, 0, result)) {
		result.error = STR_ERROR_PATH_BRIDGE_NO_ROUTE;
		result.error_tile = end_tile;
	}
	return result;
}

/**
 * Get the path tunnel of a tunnel tile, if it is one.
 * @param tile Any tile.
 * @return The tunnel, or nullptr if the tile is not a path tunnel portal.
 */
const Tunnel *GetPathTunnelIfAny(TileIndex tile)
{
	if (!IsTileType(tile, TileType::TunnelBridge) || !IsTunnel(tile)) return nullptr;
	const Tunnel *t = Tunnel::GetByTile(tile);
	return t->IsPath() ? t : nullptr;
}

/**
 * Is the tile a portal of a path tunnel?
 * @param tile Any tile.
 * @return True if the tile is a path tunnel portal.
 */
bool IsPathTunnelTile(TileIndex tile)
{
	return GetPathTunnelIfAny(tile) != nullptr;
}

/**
 * Get the route of a path tunnel or path bridge, given one of its ends.
 * @param tile Any tile.
 * @return The route, which evaluates to false if the tile is not an end of a path tunnel or path bridge.
 */
PathRouteRef GetPathRouteIfAny(TileIndex tile)
{
	PathRouteRef ref;
	if (!IsTileType(tile, TileType::TunnelBridge)) return ref;
	if (IsTunnel(tile)) {
		const Tunnel *t = Tunnel::GetByTile(tile);
		if (!t->IsPath()) return ref;
		ref.tile_n = t->tile_n;
		ref.tile_s = t->tile_s;
		ref.path = &t->path;
	} else {
		const PathBridge *pb = PathBridge::GetByTile(tile);
		if (pb == nullptr || (pb->tile_n != tile && pb->tile_s != tile)) return ref;
		ref.tile_n = pb->tile_n;
		ref.tile_s = pb->tile_s;
		ref.path = &pb->path;
		ref.is_bridge = true;
	}
	return ref;
}

/**
 * Is the tile an end of a path tunnel or a path bridge?
 * @param tile Any tile.
 * @return True if so.
 */
bool IsPathTunnelBridgeTile(TileIndex tile)
{
	return static_cast<bool>(GetPathRouteIfAny(tile));
}

int PathRouteRef::GetRouteIndex(TileIndex tile) const
{
	if (tile == this->tile_n) return 0;
	if (tile == this->tile_s) return static_cast<int>(this->path->size()) + 1;
	for (size_t i = 0; i < this->path->size(); i++) {
		if ((*this->path)[i] == tile) return static_cast<int>(i) + 1;
	}
	return -1;
}

/**
 * Determine the direction a vehicle has to move in when it is at the centre of a tile within a path tunnel.
 * @param route The tunnel route.
 * @param tile The tile the vehicle is at.
 * @param moving_dir The current moving direction of the vehicle.
 * @return The new moving direction (may be the same as moving_dir).
 */
Direction GetPathTunnelMovingDirectionAtTileCentre(const PathRouteRef &route, TileIndex tile, Direction moving_dir)
{
	if (!IsDiagonalDirection(moving_dir)) return moving_dir;

	const int index = route.GetRouteIndex(tile);
	if (index <= 0 || index >= static_cast<int>(route.GetRouteTileCount()) - 1) return moving_dir; // Not an intermediate tile

	const TileIndex prev = route.GetRouteTile(index - 1);
	const TileIndex next = route.GetRouteTile(index + 1);
	const DiagDirection d = DirToDiagDir(moving_dir);

	const TileIndex ahead = PathTunnelNeighbour(tile, d);
	if (ahead == prev || ahead == next) return moving_dir; // Already pointing along the route

	const TileIndex behind = PathTunnelNeighbour(tile, ReverseDiagDir(d));
	TileIndex target;
	if (behind == prev) {
		target = next;
	} else if (behind == next) {
		target = prev;
	} else {
		return moving_dir;
	}
	return DiagDirToDir(DiagdirBetweenTiles(tile, target));
}

/**
 * Determine whether a vehicle in a path tunnel/bridge is moving away from the given end (i.e. towards the other end).
 * @param route The route.
 * @param portal One of the ends of the tunnel/bridge.
 * @param pos_tile The tile the vehicle is currently on.
 * @param moving_dir The moving direction of the vehicle, this may be a diagonal direction on corner pieces of path bridges.
 * @return True if moving away from portal.
 */
bool IsMovingAwayFromPathTunnelPortal(const PathRouteRef &route, TileIndex portal, TileIndex pos_tile, Direction moving_dir)
{
	const int count = static_cast<int>(route.GetRouteTileCount());
	const int sign = (portal == route.tile_n) ? 1 : -1;
	const int index = route.GetRouteIndex(pos_tile);

	/* Axis aligned movement has one component, diagonal movement (corner pieces) two. */
	DiagDirection components[2] = { DiagDirection::Invalid, DiagDirection::Invalid };
	if (IsDiagonalDirection(moving_dir)) {
		components[0] = DirToDiagDir(moving_dir);
	} else {
		components[0] = DirToDiagDir(ChangeDir(moving_dir, DirDiff::Left45));
		components[1] = DirToDiagDir(ChangeDir(moving_dir, DirDiff::Right45));
	}

	if (index < 0) return components[0] == GetTunnelBridgeDirection(portal) || components[1] == GetTunnelBridgeDirection(portal);

	auto neighbour_index = [&](TileIndex neighbour) -> int {
		if (index > 0 && route.GetRouteTile(index - 1) == neighbour) return index - 1;
		if (index + 1 < count && route.GetRouteTile(index + 1) == neighbour) return index + 1;
		return -1;
	};

	for (DiagDirection d : components) {
		if (d == DiagDirection::Invalid) continue;
		const int ahead = neighbour_index(PathTunnelNeighbour(pos_tile, d));
		if (ahead >= 0) return (ahead - index) * sign > 0;
	}
	for (DiagDirection d : components) {
		if (d == DiagDirection::Invalid) continue;
		const int behind = neighbour_index(PathTunnelNeighbour(pos_tile, ReverseDiagDir(d)));
		if (behind >= 0) return (index - behind) * sign > 0;
	}

	return components[0] == GetTunnelBridgeDirection(portal);
}

/**
 * Adjust the movement of a vehicle on a path bridge or in a path tunnel, when it enters a new tile of the route.
 * The vehicle is turned to follow the piece of the tile: along the axis for straight pieces and the ends,
 * diagonally for corner pieces. It is moved to the middle of the edge it enters through, except within a diagonal
 * stretch of corner pieces, which it crosses along one line like consecutive half tile tracks.
 * @param route The route of the bridge.
 * @param old_pos_tile The tile the vehicle was on before this step.
 * @param[in,out] x New x position of the vehicle.
 * @param[in,out] y New y position of the vehicle.
 * @param[in,out] moving_dir Moving direction of the vehicle.
 * @return True if a new tile of the route was entered (and the values may have been adjusted).
 */
bool AdjustPathBridgeWormholeMovement(const PathRouteRef &route, TileIndex old_pos_tile, int &x, int &y, Direction &moving_dir)
{
	const TileIndex new_tile = TileVirtXY(x, y);
	if (new_tile == old_pos_tile) return false;
	if (DistanceManhattan(new_tile, old_pos_tile) != 1) return false;

	const int index = route.GetRouteIndex(new_tile);
	if (index < 0) return false;

	const DiagDirection d_in = DiagdirBetweenTiles(old_pos_tile, new_tile);

	/* Heading on the new tile */
	Direction heading = DiagDirToDir(d_in);
	const int count = static_cast<int>(route.GetRouteTileCount());
	if (index > 0 && index < count - 1) {
		const TileIndex a = route.GetRouteTile(index - 1);
		const TileIndex b = route.GetRouteTile(index + 1);
		if (a == old_pos_tile) {
			heading = GetPathTunnelPieceHeading(d_in, DiagdirBetweenTiles(new_tile, b));
		} else if (b == old_pos_tile) {
			heading = GetPathTunnelPieceHeading(d_in, DiagdirBetweenTiles(new_tile, a));
		}
	}

	/* A diagonal stretch of corner pieces is one straight line, like consecutive half tile tracks:
	 * the vehicle keeps its natural position. Snapping it to the middle of the entry edge would move
	 * it one unit off the line, and the vehicles of a train would alternate between two lines. */
	if (!(heading == moving_dir && !IsDiagonalDirection(moving_dir))) {
		/* Otherwise the vehicle enters the tile at the middle of the edge: only the coordinate along the edge is set,
		 * the one across it is where the step took the vehicle (the first or last unit of the tile). */
		if (DiagDirToAxis(d_in) == Axis::X) {
			y = TileY(new_tile) * TILE_SIZE + TILE_SIZE / 2;
		} else {
			x = TileX(new_tile) * TILE_SIZE + TILE_SIZE / 2;
		}
	}

	moving_dir = heading;
	return true;
}

/**
 * Get the distance in tiles along a tunnel/bridge from one of its ends.
 * For path tunnels/bridges this is measured along the route, otherwise this is the manhattan distance.
 * @param portal Tunnel/bridge end tile.
 * @param tile Tile within the tunnel/bridge.
 * @return Distance in tiles.
 */
uint GetTunnelBridgeTileDistance(TileIndex portal, TileIndex tile)
{
	const PathRouteRef route = GetPathRouteIfAny(portal);
	if (route) {
		const int index = route.GetRouteIndex(tile);
		if (index >= 0) {
			const int portal_index = route.GetRouteIndex(portal);
			return static_cast<uint>(std::abs(index - portal_index));
		}
	}
	return DistanceManhattan(portal, tile);
}

/**
 * Get the tile which is a given distance along a tunnel/bridge from one of its ends.
 * @param portal Tunnel/bridge end tile.
 * @param distance Distance in tiles.
 * @return The tile.
 */
TileIndex GetTunnelBridgeTileAtDistance(TileIndex portal, uint distance)
{
	const PathRouteRef route = GetPathRouteIfAny(portal);
	if (route) {
		const uint count = route.GetRouteTileCount();
		distance = std::min(distance, count - 1);
		return (portal == route.tile_n) ? route.GetRouteTile(distance) : route.GetRouteTile(count - 1 - distance);
	}
	return portal + static_cast<int>(distance) * TileOffsByDiagDir(GetTunnelBridgeDirection(portal));
}

/**
 * Get the length of a tunnel/bridge (without end tiles), taking path tunnels and bridges into account.
 * @param begin One end of the tunnel/bridge (must be a tunnel/bridge tile).
 * @param end The other end of the tunnel/bridge.
 * @param default_length Length to return when this is not a path tunnel/bridge.
 * @return Length of the tunnel/bridge middle part.
 */
uint GetPathTunnelLengthOrDefault(TileIndex begin, TileIndex end, uint default_length)
{
	if (IsTunnel(begin)) {
		const Tunnel *t = Tunnel::GetByTile(begin);
		if (!t->IsPath() || t->GetOtherEnd(begin) != end) return default_length;
		return static_cast<uint>(t->path.size());
	}
	const PathBridge *pb = PathBridge::GetByTile(begin);
	if (pb == nullptr || pb->GetOtherEnd(begin) != end || (pb->tile_n != begin && pb->tile_s != begin)) return default_length;
	return static_cast<uint>(pb->path.size());
}

std::vector<TileIndex> _path_tunnel_preview;
bool _path_tunnel_preview_valid = false;

/**
 * Set the path tunnel route preview shown in the viewports.
 * @param tiles The tiles of the route (both portals included), or empty to clear.
 * @param valid Whether the route can be built.
 */
void SetPathTunnelPreview(std::vector<TileIndex> &&tiles, bool valid)
{
	if (tiles == _path_tunnel_preview && valid == _path_tunnel_preview_valid) return;
	for (TileIndex t : _path_tunnel_preview) MarkTileDirtyByTile(t);
	_path_tunnel_preview = std::move(tiles);
	_path_tunnel_preview_valid = valid;
	for (TileIndex t : _path_tunnel_preview) MarkTileDirtyByTile(t);
}
