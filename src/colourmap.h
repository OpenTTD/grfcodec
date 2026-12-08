/*
 * This file is part of GRFCodec.
 * GRFCodec is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * GRFCodec is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <http://www.gnu.org/licenses/>.
 */

/** @file Definitions for colour maps. */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

/** Number of entries in a colour map. */
static constexpr size_t COLOURMAP_SIZE = 256;

/** Colour remap type for converting palette indexes. */
class ColourMap : public std::array<uint8_t, COLOURMAP_SIZE> {
};

extern const ColourMap default_colourmap;
extern const std::array<const ColourMap *, 2> colourmaps;
