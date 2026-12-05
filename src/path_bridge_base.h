/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file path_bridge_base.h Base for path (non-straight) bridges. */

#ifndef PATH_BRIDGE_BASE_H
#define PATH_BRIDGE_BASE_H

#include "tile_type.h"
#include "core/pool_type.hpp"
#include <vector>

struct PathBridgeIDTag : public PoolIDTraits<uint32_t, 0x1000000, 0xFFFFFFFF> {};
using PathBridgeID = PoolID<PathBridgeIDTag>; ///< Type for the unique identifier of path bridges.

struct PathBridge;
using PathBridgePool = Pool<PathBridge, PathBridgeID, 64>;
extern PathBridgePool _path_bridge_pool;

/**
 * A path bridge: a rail bridge between two ordinary bridge heads, whose middle part follows a route of
 * edge-adjacent tiles. Each middle tile is either a straight piece or a 45 degree corner piece.
 * The middle tiles have the "bridge above" map bits set, like the middle tiles of straight bridges.
 */
struct PathBridge : PathBridgePool::PoolItem<&_path_bridge_pool> {
	TileIndex tile_n = INVALID_TILE; ///< North (lowest index) head of the bridge.
	TileIndex tile_s = INVALID_TILE; ///< South (highest index) head of the bridge.
	std::vector<TileIndex> path;     ///< Middle tiles in order from tile_n to tile_s.

	PathBridge(PathBridgeID index) : PoolItemBase(index) {}
	PathBridge(PathBridgeID index, TileIndex tile_n, TileIndex tile_s, std::vector<TileIndex> &&path) :
		PoolItemBase(index), tile_n(tile_n), tile_s(tile_s), path(std::move(path))
	{
		this->UpdateIndexes();
	}
	~PathBridge();

	inline TileIndex GetOtherEnd(TileIndex tile) const { return this->tile_n == tile ? this->tile_s : this->tile_n; }

	/** Number of tiles of the full route, both heads included. */
	inline uint GetRouteTileCount() const { return static_cast<uint>(this->path.size()) + 2; }

	/** Get tile of the full route by index: 0 = tile_n, GetRouteTileCount() - 1 = tile_s. */
	inline TileIndex GetRouteTile(uint index) const
	{
		if (index == 0) return this->tile_n;
		if (index > this->path.size()) return this->tile_s;
		return this->path[index - 1];
	}

	int GetRouteIndex(TileIndex tile) const;

	void UpdateIndexes();

	static PathBridge *GetByTile(TileIndex tile);

	static void PreCleanPool();
};

#endif /* PATH_BRIDGE_BASE_H */
