/*
 * This file is part of GRFCodec.
 * GRFCodec is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * GRFCodec is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <http://www.gnu.org/licenses/>.
 */

/** @file Implementation of colour maps. */

#include "colourmap.h"

#include <numeric>

#include "conv.h"

/**
 * Generate the default colour map with no index changes.
 * @return The colour map.
 */
static constexpr auto GenerateDefaultColourMap()
{
	ColourMap map{};
	std::iota(map.begin(), map.end(), 0);
	return map;
}

/** The default colour map with no index changes. */
constexpr ColourMap default_colourmap = GenerateDefaultColourMap();

/** Colour maps for conversion between DOS and Windows game palettes. */
const std::array<const ColourMap *, 2> colourmaps{
	&palmap_dos_to_windows,
	&palmap_windows_to_dos,
};
