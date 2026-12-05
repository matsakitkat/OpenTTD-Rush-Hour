/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file underground_station_base.h Base for underground rail stations. */

#ifndef UNDERGROUND_STATION_BASE_H
#define UNDERGROUND_STATION_BASE_H

#include "tile_type.h"
#include "tilearea_type.h"
#include "station_type.h"
#include "rail_type.h"
#include "company_type.h"
#include "direction_type.h"
#include "core/pool_type.hpp"
#include <vector>

struct UndergroundStationIDTag : public PoolIDTraits<uint32_t, 0x1000000, 0xFFFFFFFF> {};
using UndergroundStationID = PoolID<UndergroundStationIDTag>; ///< Type for the unique identifier of underground stations.

struct UndergroundLinkIDTag : public PoolIDTraits<uint32_t, 0x1000000, 0xFFFFFFFF> {};
using UndergroundLinkID = PoolID<UndergroundLinkIDTag>; ///< Type for the unique identifier of underground links.

struct UndergroundStation;
using UndergroundStationPool = Pool<UndergroundStation, UndergroundStationID, 64>;
extern UndergroundStationPool _underground_station_pool;

/**
 * Platforms of a rail station, one level below the surface.
 * The surface tiles above are not changed, the platforms are stored here instead of in the map.
 * The tile just beyond each end of each platform (along the axis) is a "box": a place where a path tunnel can connect.
 */
struct UndergroundStation : UndergroundStationPool::PoolItem<&_underground_station_pool> {
	StationID station = StationID::Invalid(); ///< The station the platforms belong to.
	TileIndex tile = INVALID_TILE;            ///< North tile of the area.
	Axis axis = Axis::X;                      ///< Direction of the platforms.
	uint8_t numtracks = 0;                    ///< Number of platforms.
	uint8_t plat_len = 0;                     ///< Length of the platforms.
	uint8_t height = 0;                       ///< Height of the platforms (one level below the lowest ground above).
	RailType railtype = INVALID_RAILTYPE;     ///< Rail type of the platforms.
	Owner owner = INVALID_OWNER;              ///< Owner of the platforms.

	UndergroundStation(UndergroundStationID index) : PoolItemBase(index) {}
	UndergroundStation(UndergroundStationID index, StationID station, TileIndex tile, Axis axis, uint8_t numtracks, uint8_t plat_len, uint8_t height, RailType railtype, Owner owner) :
		PoolItemBase(index), station(station), tile(tile), axis(axis), numtracks(numtracks), plat_len(plat_len), height(height), railtype(railtype), owner(owner)
	{
		this->UpdateIndexes();
	}
	~UndergroundStation();

	TileArea GetArea() const;
	TileIndex GetPlatformTile(uint platform, uint pos) const;
	TileIndex GetBoxTile(uint platform, bool south_end) const;
	DiagDirection GetBoxDirection(bool south_end) const;

	void UpdateIndexes();

	UndergroundLinkID GetLink(uint platform, bool south_end) const;

	static UndergroundStation *GetByTile(TileIndex tile);
	static bool StationHasPlatforms(StationID station);
	static void PreCleanPool();
};

/** A connection box: one end of one platform of an underground station. */
struct UndergroundBox {
	UndergroundStationID station = UndergroundStationID::Invalid(); ///< The underground station.
	uint8_t platform = 0;                                            ///< Platform number.
	bool south_end = false;                                          ///< Which end of the platform.

	bool IsValid() const { return this->station != UndergroundStationID::Invalid(); }
	bool operator==(const UndergroundBox &other) const = default;
	UndergroundStation *GetStation() const { return UndergroundStation::Get(this->station); }
	TileIndex GetTile() const { return this->GetStation()->GetBoxTile(this->platform, this->south_end); }
	DiagDirection GetDirection() const { return this->GetStation()->GetBoxDirection(this->south_end); }
};

UndergroundBox GetUndergroundBoxAt(TileIndex tile);
bool IsUndergroundStationInWay(TileIndex tile, int z);
void SetUndergroundBoxHighlight(bool show);

struct UndergroundLink;
using UndergroundLinkPool = Pool<UndergroundLink, UndergroundLinkID, 64>;
extern UndergroundLinkPool _underground_link_pool;

/**
 * A tunnel piece which connects a box of an underground station with a tunnel portal on the surface or with another box.
 * Links, boxes and platforms form chains. A chain with a portal at both ends is a (path) tunnel between the two portals,
 * which runs through the platforms. A chain with one portal is a tunnel which is not open (yet).
 */
struct UndergroundLink : UndergroundLinkPool::PoolItem<&_underground_link_pool> {
	/* End A */
	TileIndex a_portal = INVALID_TILE;                                 ///< Portal tile, or INVALID_TILE when end A is a box.
	UndergroundStationID a_station = UndergroundStationID::Invalid(); ///< Box station (when end A is a box).
	uint8_t a_platform = 0;                                            ///< Box platform.
	bool a_south = false;                                              ///< Box end.
	/* End B */
	TileIndex b_portal = INVALID_TILE;
	UndergroundStationID b_station = UndergroundStationID::Invalid();
	uint8_t b_platform = 0;
	bool b_south = false;

	std::vector<TileIndex> path;      ///< Tiles between end A and end B (exclusive), in order from A to B.
	std::vector<uint8_t> path_heights; ///< Height of each tile of path (empty: all at 'height').
	uint8_t height = 0;               ///< Height of the link.
	RailType railtype = INVALID_RAILTYPE; ///< Rail type.
	Owner owner = INVALID_OWNER;      ///< Owner.

	UndergroundLink(UndergroundLinkID index) : PoolItemBase(index) {}
	~UndergroundLink();

	inline bool IsPortal(bool b) const { return (b ? this->b_portal : this->a_portal) != INVALID_TILE; }
	inline TileIndex GetPortal(bool b) const { return b ? this->b_portal : this->a_portal; }
	inline uint8_t GetPathTileHeight(size_t i) const { return this->path_heights.empty() ? this->height : this->path_heights[i]; }
	inline UndergroundBox GetBox(bool b) const
	{
		return b ? UndergroundBox{ this->b_station, this->b_platform, this->b_south } : UndergroundBox{ this->a_station, this->a_platform, this->a_south };
	}
	void SetPortal(bool b, TileIndex tile);
	void SetBox(bool b, const UndergroundBox &box);

	void UpdateIndexes();

	static UndergroundLink *GetByPortal(TileIndex tile);
	static void PreCleanPool();
};

/** A chain of underground links, boxes and platforms. */
struct UndergroundChain {
	std::vector<UndergroundLink *> links; ///< Links of the chain.
	TileIndex portal_first = INVALID_TILE; ///< Portal at the start of the chain, if any.
	TileIndex portal_last = INVALID_TILE;  ///< Portal at the end of the chain, if any.
	std::vector<TileIndex> tiles;          ///< Tiles from the start to the end of the chain (portals excluded).
	std::vector<uint8_t> heights;          ///< Height of each tile of 'tiles'.
};

UndergroundChain CollectUndergroundChain(UndergroundLink *start);

/** Maintenance of underground infrastructure is 1.2 times that of the same infrastructure on the surface. */
inline uint UndergroundMaintenanceUnits(uint units) { return (units * 6 + 2) / 5; }

/** Station tiles counted in the company infrastructure for an underground station. */
inline uint GetUndergroundStationInfrastructureStation(const UndergroundStation *us) { return UndergroundMaintenanceUnits(us->numtracks * us->plat_len); }
/** Rail pieces counted in the company infrastructure for an underground station. */
inline uint GetUndergroundStationInfrastructureRail(const UndergroundStation *us) { return UndergroundMaintenanceUnits(us->numtracks * us->plat_len); }
/** Rail pieces counted in the company infrastructure for an underground link (like tunnel tiles, portals included). */
inline uint GetUndergroundLinkInfrastructureRail(const UndergroundLink *l)
{
	const uint tiles = static_cast<uint>(l->path.size()) + (l->IsPortal(false) ? 1 : 0) + (l->IsPortal(true) ? 1 : 0);
	return UndergroundMaintenanceUnits(tiles * 4); // TUNNELBRIDGE_TRACKBIT_FACTOR
}
void UpdateUndergroundInfrastructure(Owner owner, RailType rt, int station, int rail);
void CollectUndergroundNetwork(UndergroundStation *station, UndergroundLink *link, std::vector<UndergroundStation *> &stations, std::vector<UndergroundLink *> &links);
bool TunnelHasUndergroundPlatforms(TileIndex portal, StationID station = StationID::Invalid());

#endif /* UNDERGROUND_STATION_BASE_H */
