/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file tunnel_base.h Base for all tunnels */

#ifndef TUNNEL_BASE_H
#define TUNNEL_BASE_H

#include "tunnel_map.h"
#include "core/pool_type.hpp"
#include <vector>

struct Tunnel;

using TunnelPool = Pool<Tunnel, TunnelID, 64>;
extern TunnelPool _tunnel_pool;

struct Tunnel : TunnelPool::PoolItem<&_tunnel_pool> {
	TileIndex tile_n = INVALID_TILE; ///< North tile of tunnel.
	TileIndex tile_s = INVALID_TILE; ///< South tile of tunnel.
	uint8_t height = 0;              ///< Tunnel height
	bool is_chunnel = false;         ///< Whether this tunnel is a chunnel
	uint8_t style_n = 0;             ///< Style (new signals) of north tile of tunnel.
	uint8_t style_s = 0;             ///< Style (new signals) of south tile of tunnel.
	std::vector<TileIndex> path;     ///< Path tunnel: intermediate (underground) tiles in order from tile_n to tile_s. Empty for straight tunnels.
	std::vector<uint8_t> path_heights; ///< Path tunnel: height of each tile of path (empty: all tiles at 'height'). Routes dip below other tunnels.
	bool pending = false;            ///< Tunnel to an underground station with a single portal (tile_n == tile_s): trains reverse at the end of the platform.

	Tunnel(TunnelID index) : PoolItemBase(index) {}
	~Tunnel();

	Tunnel(TunnelID index, TileIndex tile_n, TileIndex tile_s, uint8_t height, bool is_chunnel) :
		PoolItemBase(index), tile_n(tile_n), tile_s(tile_s), height(height), is_chunnel(is_chunnel)
	{
		this->UpdateIndexes();
	}

	Tunnel(TunnelID index, TileIndex tile_n, TileIndex tile_s, uint8_t height, std::vector<TileIndex> &&path, std::vector<uint8_t> &&path_heights = {}) :
		PoolItemBase(index), tile_n(tile_n), tile_s(tile_s), height(height), is_chunnel(false), path(std::move(path)), path_heights(std::move(path_heights))
	{
		if (this->path_heights.size() != this->path.size()) this->path_heights.clear();
		this->UpdateIndexes();
	}

	/** Height of the i-th tile of the path of a path tunnel. */
	inline uint8_t GetPathTileHeight(size_t i) const { return this->path_heights.empty() ? this->height : this->path_heights[i]; }

	inline TileIndex GetOtherEnd(TileIndex tile) const
	{
		return this->tile_n == tile ? this->tile_s : this->tile_n;
	}

	/** Is this a path (non-straight) tunnel? */
	inline bool IsPath() const { return !this->path.empty(); }

	/** Is this a tunnel with a single portal, which ends at an underground station platform? */
	inline bool IsDeadEnd() const { return this->tile_n == this->tile_s; }

	/** Number of tiles in the full route, including both portals (path tunnels only). A dead end has one portal. */
	inline uint GetRouteTileCount() const { return static_cast<uint>(this->path.size()) + (this->IsDeadEnd() ? 1 : 2); }

	/** Get tile of the full route by index: 0 = tile_n, GetRouteTileCount() - 1 = tile_s (path tunnels only). */
	inline TileIndex GetRouteTile(uint index) const
	{
		if (index == 0) return this->tile_n;
		if (index > this->path.size()) return this->tile_s;
		return this->path[index - 1];
	}

	int GetRouteIndex(TileIndex tile) const;

	inline uint8_t GetSignalStyle(TileIndex tile) const
	{
		return this->tile_n == tile ? this->style_n : this->style_s;
	}

	void UpdateIndexes();

	static inline Tunnel *GetByTile(TileIndex tile)
	{
		return Tunnel::Get(GetTunnelIndex(tile));
	}

	static void PreCleanPool();
};

#endif /* TUNNEL_BASE_H */
