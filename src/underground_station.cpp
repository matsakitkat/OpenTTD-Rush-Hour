/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file underground_station.cpp Pool and tile index of underground rail stations. */

#include "stdafx.h"
#include "underground_station_base.h"
#include "map_func.h"
#include "tunnel_base.h"
#include "tunnelbridge_map.h"
#include "core/pool_func.hpp"
#include "3rdparty/robin_hood/robin_hood.h"
#include <algorithm>

#include "safeguards.h"

UndergroundStationPool _underground_station_pool("UndergroundStation");
INSTANTIATE_POOL_METHODS(UndergroundStation)

/** Platform tiles of all underground stations. */
static robin_hood::unordered_map<TileIndex, UndergroundStationID> _underground_station_tile_index;
/** Box tiles of all underground stations. */
static robin_hood::unordered_map<TileIndex, UndergroundBox> _underground_box_index;
/** Links attached to boxes, keyed by GetBoxKey(). */
static robin_hood::unordered_map<uint64_t, UndergroundLinkID> _underground_box_link_index;
/** Links attached to portals. */
static robin_hood::unordered_map<TileIndex, UndergroundLinkID> _underground_portal_link_index;
/** Tiles of links. */
static robin_hood::unordered_map<TileIndex, std::pair<UndergroundLinkID, uint8_t>> _underground_link_tile_index;

UndergroundLinkPool _underground_link_pool("UndergroundLink");
INSTANTIATE_POOL_METHODS(UndergroundLink)

static uint64_t GetBoxKey(UndergroundStationID station, uint platform, bool south_end)
{
	return (static_cast<uint64_t>(station.base()) << 16) | (platform << 1) | (south_end ? 1 : 0);
}

UndergroundStation::~UndergroundStation()
{
	if (CleaningPool()) return;
	for (TileIndex t : this->GetArea()) {
		auto it = _underground_station_tile_index.find(t);
		if (it != _underground_station_tile_index.end() && it->second == this->index) _underground_station_tile_index.erase(it);
	}
	for (uint p = 0; p < this->numtracks; p++) {
		for (bool south : { false, true }) {
			auto it = _underground_box_index.find(this->GetBoxTile(p, south));
			if (it != _underground_box_index.end() && it->second.station == this->index) _underground_box_index.erase(it);
		}
	}
}

/** Add the platform and box tiles to the tile index. */
void UndergroundStation::UpdateIndexes()
{
	for (TileIndex t : this->GetArea()) _underground_station_tile_index[t] = this->index;
	for (uint p = 0; p < this->numtracks; p++) {
		for (bool south : { false, true }) {
			_underground_box_index[this->GetBoxTile(p, south)] = UndergroundBox{ this->index, static_cast<uint8_t>(p), south };
		}
	}
}

/**
 * Get the link attached to a box.
 * @param platform Platform number.
 * @param south_end Which end.
 * @return The link, or UndergroundLinkID::Invalid() when the box is not connected.
 */
UndergroundLinkID UndergroundStation::GetLink(uint platform, bool south_end) const
{
	auto it = _underground_box_link_index.find(GetBoxKey(this->index, platform, south_end));
	return it == _underground_box_link_index.end() ? UndergroundLinkID::Invalid() : it->second;
}

/**
 * Get the box on a tile.
 * @param tile Any tile.
 * @return The box, or an invalid box if there is none.
 */
UndergroundBox GetUndergroundBoxAt(TileIndex tile)
{
	if (_underground_box_index.empty()) return {};
	auto it = _underground_box_index.find(tile);
	return it == _underground_box_index.end() ? UndergroundBox{} : it->second;
}

/** Get the area of the platforms. */
TileArea UndergroundStation::GetArea() const
{
	if (this->axis == Axis::X) return TileArea(this->tile, this->plat_len, this->numtracks);
	return TileArea(this->tile, this->numtracks, this->plat_len);
}

/**
 * Get a tile of a platform.
 * @param platform Platform number, 0 = the one at the north tile.
 * @param pos Position along the platform, 0 = north end.
 */
TileIndex UndergroundStation::GetPlatformTile(uint platform, uint pos) const
{
	if (this->axis == Axis::X) return TileAddXY(this->tile, pos, platform);
	return TileAddXY(this->tile, platform, pos);
}

/**
 * Get the connection box of a platform: the tile just beyond one of its ends.
 * @param platform Platform number.
 * @param south_end False for the north end, true for the south end.
 */
TileIndex UndergroundStation::GetBoxTile(uint platform, bool south_end) const
{
	const TileIndex end = this->GetPlatformTile(platform, south_end ? this->plat_len - 1 : 0);
	return TileAddByDiagDir(end, this->GetBoxDirection(south_end));
}

/**
 * Get the direction from a platform end towards its box (i.e. away from the platform).
 * @param south_end False for the north end, true for the south end.
 */
DiagDirection UndergroundStation::GetBoxDirection(bool south_end) const
{
	if (this->axis == Axis::X) return south_end ? DiagDirection::SW : DiagDirection::NE;
	return south_end ? DiagDirection::SE : DiagDirection::NW;
}

/**
 * Get the underground station with a platform on a tile.
 * @param tile Any tile.
 * @return The underground station, or nullptr if none.
 */
UndergroundStation *UndergroundStation::GetByTile(TileIndex tile)
{
	if (_underground_station_tile_index.empty()) return nullptr;
	auto it = _underground_station_tile_index.find(tile);
	if (it == _underground_station_tile_index.end()) return nullptr;
	return UndergroundStation::Get(it->second);
}

/**
 * Does a station have underground platforms?
 * @param station The station.
 */
bool UndergroundStation::StationHasPlatforms(StationID station)
{
	for (const UndergroundStation *us : UndergroundStation::Iterate()) {
		if (us->station == station) return true;
	}
	return false;
}

/** Underground station pool is about to be cleaned. */
void UndergroundStation::PreCleanPool()
{
	_underground_station_tile_index.clear();
	_underground_box_index.clear();
}

UndergroundLink::~UndergroundLink()
{
	if (CleaningPool()) return;
	for (bool b : { false, true }) {
		if (this->IsPortal(b)) {
			auto it = _underground_portal_link_index.find(this->GetPortal(b));
			if (it != _underground_portal_link_index.end() && it->second == this->index) _underground_portal_link_index.erase(it);
		} else {
			const UndergroundBox box = this->GetBox(b);
			auto it = _underground_box_link_index.find(GetBoxKey(box.station, box.platform, box.south_end));
			if (it != _underground_box_link_index.end() && it->second == this->index) _underground_box_link_index.erase(it);
		}
	}
	for (TileIndex t : this->path) {
		auto it = _underground_link_tile_index.find(t);
		if (it != _underground_link_tile_index.end() && it->second.first == this->index) _underground_link_tile_index.erase(it);
	}
}

void UndergroundLink::SetPortal(bool b, TileIndex tile)
{
	(b ? this->b_portal : this->a_portal) = tile;
}

void UndergroundLink::SetBox(bool b, const UndergroundBox &box)
{
	if (b) {
		this->b_portal = INVALID_TILE;
		this->b_station = box.station;
		this->b_platform = box.platform;
		this->b_south = box.south_end;
	} else {
		this->a_portal = INVALID_TILE;
		this->a_station = box.station;
		this->a_platform = box.platform;
		this->a_south = box.south_end;
	}
}

/** Add the link to the indexes of portals, boxes and tiles. */
void UndergroundLink::UpdateIndexes()
{
	for (bool b : { false, true }) {
		if (this->IsPortal(b)) {
			_underground_portal_link_index[this->GetPortal(b)] = this->index;
		} else {
			const UndergroundBox box = this->GetBox(b);
			_underground_box_link_index[GetBoxKey(box.station, box.platform, box.south_end)] = this->index;
		}
	}
	if (this->path_heights.size() != this->path.size()) this->path_heights.clear();
	for (size_t i = 0; i < this->path.size(); i++) _underground_link_tile_index[this->path[i]] = { this->index, this->GetPathTileHeight(i) };
}

/**
 * Get the link attached to a tunnel portal.
 * @param tile Any tile.
 * @return The link, or nullptr.
 */
UndergroundLink *UndergroundLink::GetByPortal(TileIndex tile)
{
	if (_underground_portal_link_index.empty()) return nullptr;
	auto it = _underground_portal_link_index.find(tile);
	return it == _underground_portal_link_index.end() ? nullptr : UndergroundLink::Get(it->second);
}

/** Underground link pool is about to be cleaned. */
void UndergroundLink::PreCleanPool()
{
	_underground_box_link_index.clear();
	_underground_portal_link_index.clear();
	_underground_link_tile_index.clear();
}

/**
 * Is there an underground station platform on a tile at a given height?
 * @param tile The tile.
 * @param z The height.
 */
bool IsUndergroundStationInWay(TileIndex tile, int z)
{
	const UndergroundStation *us = UndergroundStation::GetByTile(tile);
	if (us != nullptr && us->height == z) return true;
	const UndergroundBox box = GetUndergroundBoxAt(tile);
	if (box.IsValid() && box.GetStation()->height == z) return true;
	if (!_underground_link_tile_index.empty()) {
		auto it = _underground_link_tile_index.find(tile);
		if (it != _underground_link_tile_index.end() && it->second.second == z) return true;
	}
	return false;
}

/** Append the tiles of a platform, from one end to the other. */
static void AppendUndergroundPlatform(UndergroundChain &chain, const UndergroundStation *us, uint platform, bool from_south)
{
	for (uint i = 0; i < us->plat_len; i++) {
		chain.tiles.push_back(us->GetPlatformTile(platform, from_south ? us->plat_len - 1 - i : i));
		chain.heights.push_back(us->height);
	}
}

/** Append a box to a chain. */
static void AppendUndergroundBox(UndergroundChain &chain, const UndergroundBox &box)
{
	chain.tiles.push_back(box.GetTile());
	chain.heights.push_back(box.GetStation()->height);
}

/** Which end of a link is attached to a box? */
static bool GetUndergroundLinkEndAtBox(const UndergroundLink *l, const UndergroundBox &box)
{
	return !l->IsPortal(true) && l->GetBox(true) == box;
}

/**
 * Collect the chain which contains a link.
 * @param start A link of the chain.
 * @return The chain.
 */
UndergroundChain CollectUndergroundChain(UndergroundLink *start)
{
	UndergroundChain chain;

	/* Walk outwards through end A until an end of the chain is found. */
	robin_hood::unordered_flat_set<UndergroundLinkID> seen;
	UndergroundLink *cur = start;
	bool out_b = false; // end through which we leave 'cur'
	for (;;) {
		seen.insert(cur->index);
		if (cur->IsPortal(out_b)) break;
		const UndergroundBox box = cur->GetBox(out_b);
		const UndergroundLinkID next_id = box.GetStation()->GetLink(box.platform, !box.south_end);
		if (next_id == UndergroundLinkID::Invalid() || seen.contains(next_id)) break;
		UndergroundLink *next = UndergroundLink::Get(next_id);
		const UndergroundBox other{ box.station, box.platform, !box.south_end };
		out_b = !GetUndergroundLinkEndAtBox(next, other);
		cur = next;
	}

	/* 'cur' end 'out_b' is the start of the chain. Walk forwards from it. */
	bool in_b = out_b;
	if (cur->IsPortal(in_b)) {
		chain.portal_first = cur->GetPortal(in_b);
	} else {
		/* Dead end: the platform beyond the box, from its unconnected end */
		const UndergroundBox box = cur->GetBox(in_b);
		AppendUndergroundPlatform(chain, box.GetStation(), box.platform, !box.south_end);
		AppendUndergroundBox(chain, box);
	}

	seen.clear();
	for (;;) {
		seen.insert(cur->index);
		chain.links.push_back(cur);
		const size_t n = cur->path.size();
		for (size_t i = 0; i < n; i++) {
			const size_t k = in_b ? n - 1 - i : i;
			chain.tiles.push_back(cur->path[k]);
			chain.heights.push_back(cur->GetPathTileHeight(k));
		}
		const bool out = !in_b;
		if (cur->IsPortal(out)) {
			chain.portal_last = cur->GetPortal(out);
			break;
		}
		const UndergroundBox box = cur->GetBox(out);
		const UndergroundStation *us = box.GetStation();
		AppendUndergroundBox(chain, box);
		AppendUndergroundPlatform(chain, us, box.platform, box.south_end);
		const UndergroundLinkID next_id = us->GetLink(box.platform, !box.south_end);
		if (next_id == UndergroundLinkID::Invalid() || seen.contains(next_id)) break; // dead end, or a loop
		const UndergroundBox other{ box.station, box.platform, !box.south_end };
		AppendUndergroundBox(chain, other);
		cur = UndergroundLink::Get(next_id);
		in_b = GetUndergroundLinkEndAtBox(cur, other);
	}
	return chain;
}

/**
 * Does the tunnel of a portal run through platforms of underground stations?
 * @param portal A tunnel portal tile.
 * @param station Only consider platforms of this station, or StationID::Invalid() for any station.
 * @return True if so.
 */
bool TunnelHasUndergroundPlatforms(TileIndex portal, StationID station)
{
	if (_underground_station_tile_index.empty() || UndergroundLink::GetByPortal(portal) == nullptr) return false;
	const Tunnel *t = Tunnel::GetByTile(portal);
	for (TileIndex tile : t->path) {
		const UndergroundStation *us = UndergroundStation::GetByTile(tile);
		if (us != nullptr && (station == StationID::Invalid() || us->station == station)) return true;
	}
	return false;
}

/**
 * Collect all underground stations and links which are connected with each other, starting at a station or a link.
 * @param station Start station, or nullptr.
 * @param link Start link, or nullptr.
 * @param[in,out] stations The stations of the network are added (each once).
 * @param[in,out] links The links of the network are added (each once).
 */
void CollectUndergroundNetwork(UndergroundStation *station, UndergroundLink *link, std::vector<UndergroundStation *> &stations, std::vector<UndergroundLink *> &links)
{
	std::vector<UndergroundStation *> todo_stations;
	std::vector<UndergroundLink *> todo_links;
	auto add_station = [&](UndergroundStation *us) {
		if (std::find(stations.begin(), stations.end(), us) != stations.end()) return;
		stations.push_back(us);
		todo_stations.push_back(us);
	};
	auto add_link = [&](UndergroundLink *l) {
		if (std::find(links.begin(), links.end(), l) != links.end()) return;
		links.push_back(l);
		todo_links.push_back(l);
	};
	if (station != nullptr) add_station(station);
	if (link != nullptr) add_link(link);
	while (!todo_stations.empty() || !todo_links.empty()) {
		if (!todo_stations.empty()) {
			UndergroundStation *us = todo_stations.back();
			todo_stations.pop_back();
			for (uint p = 0; p < us->numtracks; p++) {
				for (bool south : { false, true }) {
					const UndergroundLinkID id = us->GetLink(p, south);
					if (id != UndergroundLinkID::Invalid()) add_link(UndergroundLink::Get(id));
				}
			}
		} else {
			UndergroundLink *l = todo_links.back();
			todo_links.pop_back();
			for (bool b : { false, true }) {
				if (!l->IsPortal(b)) add_station(l->GetBox(b).GetStation());
			}
		}
	}
}
