/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file tunnel_sl.cpp Code handling saving and loading of tunnels */

#include "../stdafx.h"
#include "../tunnel_base.h"
#include "../path_bridge_base.h"
#include "../underground_station_base.h"
#include "../diagonal_station_base.h"

#include "saveload.h"

#include "../safeguards.h"


static const NamedSaveLoad _tunnel_desc[] = {
	NSL("tile_n",     SLE_VAR(Tunnel, tile_n, SLE_UINT32)),
	NSL("tile_s",     SLE_VAR(Tunnel, tile_s, SLE_UINT32)),
	NSL("height",     SLE_VAR(Tunnel, height, SLE_UINT8)),
	NSL("is_chunnel", SLE_VAR(Tunnel, is_chunnel, SLE_BOOL)),
	NSL("style",      SLE_CONDVAR_X(Tunnel, style_n, SLE_UINT8, SL_MIN_VERSION, SL_MAX_VERSION, SlXvFeatureTest(XSLFTO_AND, XSLFI_NEW_SIGNAL_STYLES, 1, 4))),
	NSL("style_n",    SLE_CONDVAR_X(Tunnel, style_n, SLE_UINT8, SL_MIN_VERSION, SL_MAX_VERSION, SlXvFeatureTest(XSLFTO_AND, XSLFI_NEW_SIGNAL_STYLES, 5))),
	NSL("style_s",    SLE_CONDVAR_X(Tunnel, style_s, SLE_UINT8, SL_MIN_VERSION, SL_MAX_VERSION, SlXvFeatureTest(XSLFTO_AND, XSLFI_NEW_SIGNAL_STYLES, 5))),
	NSL("path",       SLE_CONDVARVEC_X(Tunnel, path, SLE_UINT32, SL_MIN_VERSION, SL_MAX_VERSION, SlXvFeatureTest(XSLFTO_AND, XSLFI_PATH_TUNNELS, 1))),
	NSL("path_heights", SLE_CONDVARVEC_X(Tunnel, path_heights, SLE_UINT8, SL_MIN_VERSION, SL_MAX_VERSION, SlXvFeatureTest(XSLFTO_AND, XSLFI_PATH_TUNNELS, 2))),
	NSL("pending",    SLE_CONDVAR_X(Tunnel, pending, SLE_BOOL, SL_MIN_VERSION, SL_MAX_VERSION, SlXvFeatureTest(XSLFTO_AND, XSLFI_UNDERGROUND_STATIONS, 1))),
};

static void Save_TUNN()
{
	SaveLoadTableData slt = SlTableHeader(_tunnel_desc);

	for (Tunnel *tunnel : Tunnel::Iterate()) {
		SlSetArrayIndex(tunnel->index);
		SlObjectSaveFiltered(tunnel, slt);
	}
}

static void Load_TUNN()
{
	SaveLoadTableData slt = SlTableHeaderOrRiff(_tunnel_desc);

	int index;
	while ((index = SlIterateArray()) != -1) {
		Tunnel *tunnel = Tunnel::CreateAtIndex(TunnelID(index));
		SlObjectLoadFiltered(tunnel, slt);
		tunnel->UpdateIndexes();
	}
}


static const NamedSaveLoad _path_bridge_desc[] = {
	NSL("tile_n", SLE_VAR(PathBridge, tile_n, SLE_UINT32)),
	NSL("tile_s", SLE_VAR(PathBridge, tile_s, SLE_UINT32)),
	NSL("path",   SLE_VARVEC(PathBridge, path, SLE_UINT32)),
};

static void Save_PBRG()
{
	SaveLoadTableData slt = SlTableHeader(_path_bridge_desc);

	for (PathBridge *pb : PathBridge::Iterate()) {
		SlSetArrayIndex(pb->index);
		SlObjectSaveFiltered(pb, slt);
	}
}

static void Load_PBRG()
{
	SaveLoadTableData slt = SlTableHeader(_path_bridge_desc);

	int index;
	while ((index = SlIterateArray()) != -1) {
		PathBridge *pb = PathBridge::CreateAtIndex(PathBridgeID(index));
		SlObjectLoadFiltered(pb, slt);
		pb->UpdateIndexes();
	}
}

static const NamedSaveLoad _underground_station_desc[] = {
	NSL("station",   SLE_VAR(UndergroundStation, station,   SLE_UINT16)),
	NSL("tile",      SLE_VAR(UndergroundStation, tile,      SLE_UINT32)),
	NSL("axis",      SLE_VAR(UndergroundStation, axis,      SLE_UINT8)),
	NSL("numtracks", SLE_VAR(UndergroundStation, numtracks, SLE_UINT8)),
	NSL("plat_len",  SLE_VAR(UndergroundStation, plat_len,  SLE_UINT8)),
	NSL("height",    SLE_VAR(UndergroundStation, height,    SLE_UINT8)),
	NSL("railtype",  SLE_VAR(UndergroundStation, railtype,  SLE_UINT8)),
	NSL("owner",     SLE_VAR(UndergroundStation, owner,     SLE_UINT8)),
};

static void Save_UGST()
{
	SaveLoadTableData slt = SlTableHeader(_underground_station_desc);

	for (UndergroundStation *us : UndergroundStation::Iterate()) {
		SlSetArrayIndex(us->index);
		SlObjectSaveFiltered(us, slt);
	}
}

static void Load_UGST()
{
	SaveLoadTableData slt = SlTableHeader(_underground_station_desc);

	int index;
	while ((index = SlIterateArray()) != -1) {
		UndergroundStation *us = UndergroundStation::CreateAtIndex(UndergroundStationID(index));
		SlObjectLoadFiltered(us, slt);
		us->UpdateIndexes();
	}
}

static const NamedSaveLoad _underground_link_desc[] = {
	NSL("a_portal",   SLE_VAR(UndergroundLink, a_portal,   SLE_UINT32)),
	NSL("a_station",  SLE_VAR(UndergroundLink, a_station,  SLE_UINT32)),
	NSL("a_platform", SLE_VAR(UndergroundLink, a_platform, SLE_UINT8)),
	NSL("a_south",    SLE_VAR(UndergroundLink, a_south,    SLE_BOOL)),
	NSL("b_portal",   SLE_VAR(UndergroundLink, b_portal,   SLE_UINT32)),
	NSL("b_station",  SLE_VAR(UndergroundLink, b_station,  SLE_UINT32)),
	NSL("b_platform", SLE_VAR(UndergroundLink, b_platform, SLE_UINT8)),
	NSL("b_south",    SLE_VAR(UndergroundLink, b_south,    SLE_BOOL)),
	NSL("path",       SLE_VARVEC(UndergroundLink, path,    SLE_UINT32)),
	NSL("path_heights", SLE_VARVEC(UndergroundLink, path_heights, SLE_UINT8)),
	NSL("height",     SLE_VAR(UndergroundLink, height,     SLE_UINT8)),
	NSL("railtype",   SLE_VAR(UndergroundLink, railtype,   SLE_UINT8)),
	NSL("owner",      SLE_VAR(UndergroundLink, owner,      SLE_UINT8)),
};

static void Save_UGLK()
{
	SaveLoadTableData slt = SlTableHeader(_underground_link_desc);

	for (UndergroundLink *ul : UndergroundLink::Iterate()) {
		SlSetArrayIndex(ul->index);
		SlObjectSaveFiltered(ul, slt);
	}
}

static void Load_UGLK()
{
	SaveLoadTableData slt = SlTableHeader(_underground_link_desc);

	int index;
	while ((index = SlIterateArray()) != -1) {
		UndergroundLink *ul = UndergroundLink::CreateAtIndex(UndergroundLinkID(index));
		SlObjectLoadFiltered(ul, slt);
		ul->UpdateIndexes();
	}
}

static const NamedSaveLoad _diagonal_platform_desc[] = {
	NSL("tile",    SLE_VAR(DiagonalPlatform, tile,    SLE_UINT32)),
	NSL("station", SLE_VAR(DiagonalPlatform, station, SLE_UINT16)),
	NSL("tracks",  SLE_VAR(DiagonalPlatform, tracks,  SLE_UINT8)),
	NSL("roof",    SLE_VAR(DiagonalPlatform, roof,    SLE_BOOL)),
	NSL("owner",   SLE_VAR(DiagonalPlatform, owner,   SLE_UINT8)),
};

static void Save_DGPL()
{
	SaveLoadTableData slt = SlTableHeader(_diagonal_platform_desc);

	for (DiagonalPlatform *dp : DiagonalPlatform::Iterate()) {
		SlSetArrayIndex(dp->index);
		SlObjectSaveFiltered(dp, slt);
	}
}

static void Load_DGPL()
{
	SaveLoadTableData slt = SlTableHeader(_diagonal_platform_desc);

	int index;
	while ((index = SlIterateArray()) != -1) {
		DiagonalPlatform *dp = DiagonalPlatform::CreateAtIndex(DiagonalPlatformID(index));
		SlObjectLoadFiltered(dp, slt);
		dp->UpdateIndexes();
	}
}

extern const ChunkHandler tunnel_chunk_handlers[] = {
	{ 'TUNN', Save_TUNN, Load_TUNN, nullptr, nullptr, ChunkType::Table },
	{ 'PBRG', Save_PBRG, Load_PBRG, nullptr, nullptr, ChunkType::Table },
	{ 'UGST', Save_UGST, Load_UGST, nullptr, nullptr, ChunkType::Table },
	{ 'UGLK', Save_UGLK, Load_UGLK, nullptr, nullptr, ChunkType::Table },
	{ 'DGPL', Save_DGPL, Load_DGPL, nullptr, nullptr, ChunkType::Table },
};

extern const ChunkHandlerTable _tunnel_chunk_handlers(tunnel_chunk_handlers);
