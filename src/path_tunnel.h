/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file path_tunnel.h Functions related to path (non-straight) tunnels. */

#ifndef PATH_TUNNEL_H
#define PATH_TUNNEL_H

#include "tile_type.h"
#include "direction_type.h"
#include "strings_type.h"
#include <vector>

struct Tunnel;

/** Result of searching an underground route for a path tunnel. */
struct PathTunnelRouteResult {
	StringID error = INVALID_STRING_ID; ///< Error message, INVALID_STRING_ID on success.
	TileIndex error_tile = INVALID_TILE; ///< Tile to highlight for the error, if any.
	std::vector<TileIndex> path;        ///< Intermediate tiles, in order from start tile to end tile.
	std::vector<uint8_t> heights;       ///< Height of each intermediate tile (tunnels may dip below other tunnels).
	int height = 0;                     ///< Tunnel height (z of the tunnel floor).
	DiagDirection start_dir = DiagDirection::Invalid; ///< Direction into the tunnel at the start tile.
	DiagDirection end_dir = DiagDirection::Invalid;   ///< Direction into the tunnel at the end tile.

	inline bool Succeeded() const { return this->error == INVALID_STRING_ID; }
};

PathTunnelRouteResult FindPathTunnelRoute(TileIndex start_tile, TileIndex end_tile);
PathTunnelRouteResult FindPathBridgeRoute(TileIndex start_tile, TileIndex end_tile);
Direction GetPathTunnelPieceHeading(DiagDirection dir_in, DiagDirection dir_out);
bool GetPathBridgeHeadZ(TileIndex tile, DiagDirection dir, int &z, bool &needs_foundation);

/** Non-owning view of the route of a path tunnel or path bridge. */
struct PathRouteRef {
	TileIndex tile_n = INVALID_TILE;              ///< North end.
	TileIndex tile_s = INVALID_TILE;              ///< South end.
	const std::vector<TileIndex> *path = nullptr; ///< Middle tiles from tile_n to tile_s, nullptr if not a path tunnel/bridge.
	bool is_bridge = false;                       ///< Whether this is a path bridge.

	explicit operator bool() const { return this->path != nullptr; }

	inline bool IsDeadEnd() const { return this->tile_n == this->tile_s; }
	inline uint GetRouteTileCount() const { return static_cast<uint>(this->path->size()) + (this->IsDeadEnd() ? 1 : 2); }
	inline TileIndex GetRouteTile(uint index) const
	{
		if (index == 0) return this->tile_n;
		if (index > this->path->size()) return this->tile_s;
		return (*this->path)[index - 1];
	}
	int GetRouteIndex(TileIndex tile) const;
	inline TileIndex GetOtherEnd(TileIndex tile) const { return this->tile_n == tile ? this->tile_s : this->tile_n; }
};

PathRouteRef GetPathRouteIfAny(TileIndex tile);
bool IsPathTunnelBridgeTile(TileIndex tile);
bool IsPathTunnelTile(TileIndex tile);
const Tunnel *GetPathTunnelIfAny(TileIndex tile);

Direction GetPathTunnelMovingDirectionAtTileCentre(const PathRouteRef &route, TileIndex tile, Direction moving_dir);
bool IsMovingAwayFromPathTunnelPortal(const PathRouteRef &route, TileIndex portal, TileIndex pos_tile, Direction moving_dir);
bool AdjustPathBridgeWormholeMovement(const PathRouteRef &route, TileIndex old_pos_tile, int &x, int &y, Direction &moving_dir);
uint GetTunnelBridgeTileDistance(TileIndex portal, TileIndex tile);
TileIndex GetTunnelBridgeTileAtDistance(TileIndex portal, uint distance);

/* GUI preview of a path tunnel route (client side only) */
extern std::vector<TileIndex> _path_tunnel_preview; ///< Full route (both portals included) to draw, empty if none.
extern bool _path_tunnel_preview_valid;             ///< Whether the previewed route can be built.
void SetPathTunnelPreview(std::vector<TileIndex> &&tiles, bool valid);

#endif /* PATH_TUNNEL_H */
