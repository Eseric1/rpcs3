#include "stdafx.h"
#include "Emu/RSX/Utils/algorithm.hpp"
#include "Emu/system_config.h"
#include "context.h"

namespace rsx
{
	GCM_tile_reference fw_device_state::get_tiled_memory_region(u32 location, u32 io_offset, u32 length) const
	{
		if (location != CELL_GCM_LOCATION_MAIN || io_offset == umax || !length)
		{
			// Local mem can be tiled but access is transparent from the memory controller.
			// Unknown IO origins and empty accesses never match.
			return {};
		}

		if (!g_cfg.video.handle_tiled_memory)
		{
			// Tiled memory sections will simply be ignored if the option is disabled.
			return {};
		}

		for (const auto& tile : tiles)
		{
			if (!tile.bound || tile.location != CELL_GCM_LOCATION_MAIN)
			{
				continue;
			}

			// NOTE: Same rule as the EA lookup, the access may span multiple contiguous tiles so match the first tile in the sequence.
			if (io_offset < tile.offset || (io_offset - tile.offset) >= tile.size)
			{
				continue;
			}

			const auto tile_base_address = iomap_table.get_addr(tile.offset);
			const auto access_ea = iomap_table.get_addr(io_offset);
			if (tile_base_address == umax || access_ea == umax || (access_ea - tile_base_address) != (io_offset - tile.offset))
			{
				// Tile IO range is unmapped or not contiguous with the access EA
				return {};
			}

			return { .base_address = tile_base_address, .tile = &tile };
		}

		return {};
	}

	GCM_tile_reference fw_device_state::get_tiled_memory_region(const utils::address_range32& range) const
	{
		if (rsx::get_location(range.start) != CELL_GCM_LOCATION_MAIN)
		{
			// Local mem can be tiled but access is transparent from the memory controller
			return {};
		}

		if (!g_cfg.video.handle_tiled_memory)
		{
			// Tiled memory sections will simply be ignored if the option is disabled.
			// TODO: This option should never be needed.
			return {};
		}

		for (const auto& tile : tiles)
		{
			if (!tile.bound || tile.location != CELL_GCM_LOCATION_MAIN)
			{
				continue;
			}

			const auto tile_base_address = iomap_table.get_addr(tile.offset);
			const auto tile_range = utils::address_range32::start_length(tile_base_address, tile.size);

			// NOTE: Some games will use contiguous ranges over multiple tiles.
			// For such reasons, checking range.inside(tile_range) is not good enough.
			// Instead, check for the first tile in the sequence.
			if (range.overlaps(tile_range) && tile_range.overlaps(range.start))
			{
				ensure(tile_base_address + 1);
				return { .base_address = tile_base_address, .tile = &tile };
			}
		}

		return {};
	}

	utils::address_range32 GCM_tile_reference::tile_align(const utils::address_range32& range) const
	{
		const auto alignment = 64 * tile->pitch;
		const u32 start_offset = rsx::align_down2(range.start - base_address, alignment);
		const u32 end_offset = rsx::align2(range.end - base_address + 1, alignment);

		return utils::address_range32::start_length(start_offset + base_address, end_offset - start_offset);
	}
}
