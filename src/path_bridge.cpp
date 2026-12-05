/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file path_bridge.cpp Pool and tile index of path (non-straight) bridges. */

#include "stdafx.h"
#include "path_bridge_base.h"
#include "core/pool_func.hpp"
#include "3rdparty/robin_hood/robin_hood.h"

#include "safeguards.h"

PathBridgePool _path_bridge_pool("PathBridge");
INSTANTIATE_POOL_METHODS(PathBridge)

/** All tiles (both heads and the middle tiles) of path bridges. A tile can only belong to one bridge. */
static robin_hood::unordered_map<TileIndex, PathBridgeID> _path_bridge_tile_index;

PathBridge::~PathBridge()
{
	if (CleaningPool()) return;

	for (uint i = 0; i < this->GetRouteTileCount(); i++) {
		auto it = _path_bridge_tile_index.find(this->GetRouteTile(i));
		if (it != _path_bridge_tile_index.end() && it->second == this->index) _path_bridge_tile_index.erase(it);
	}
}

/** Add the tiles of this bridge to the tile index. */
void PathBridge::UpdateIndexes()
{
	for (uint i = 0; i < this->GetRouteTileCount(); i++) {
		_path_bridge_tile_index[this->GetRouteTile(i)] = this->index;
	}
}

/**
 * Get the index of a tile in the full route.
 * @param tile Tile to look for.
 * @return Index (0 = tile_n, GetRouteTileCount() - 1 = tile_s), or -1 if the tile is not part of the route.
 */
int PathBridge::GetRouteIndex(TileIndex tile) const
{
	if (tile == this->tile_n) return 0;
	if (tile == this->tile_s) return static_cast<int>(this->path.size()) + 1;
	for (size_t i = 0; i < this->path.size(); i++) {
		if (this->path[i] == tile) return static_cast<int>(i) + 1;
	}
	return -1;
}

/**
 * Get the path bridge a tile belongs to (as head or middle tile).
 * @param tile Any tile.
 * @return The bridge, or nullptr if none.
 */
PathBridge *PathBridge::GetByTile(TileIndex tile)
{
	if (_path_bridge_tile_index.empty()) return nullptr;
	auto it = _path_bridge_tile_index.find(tile);
	if (it == _path_bridge_tile_index.end()) return nullptr;
	return PathBridge::Get(it->second);
}

/** Path bridge pool is about to be cleaned. */
void PathBridge::PreCleanPool()
{
	_path_bridge_tile_index.clear();
}
