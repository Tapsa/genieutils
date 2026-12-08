/*
    <one line to give the program's name and a brief idea of what it does.>
    Copyright (C) 2026  Mikko "Tapsa" P

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU Lesser General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once
#include <cstdint>
#include <vector>
#include <cstring>

namespace genie
{

// Decode one 4x4 DXT1 (BC1) block into 16 RGBA pixels (64 bytes)
inline void decodeDxt1Block(const uint8_t block[8], uint8_t out[64])
{
  uint16_t c0 = block[0] | (block[1] << 8);
  uint16_t c1 = block[2] | (block[3] << 8);
  uint32_t indices = block[4] | (block[5] << 8) | (block[6] << 16) | (block[7] << 24);

  auto expand565 = [](uint16_t c) -> uint32_t
  {
    uint32_t r = (c >> 11) & 0x1F;
    uint32_t g = (c >> 5) & 0x3F;
    uint32_t b = c & 0x1F;
    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    return (0xFF << 24) | (b << 16) | (g << 8) | r;
  };

  uint32_t colors[4];
  colors[0] = expand565(c0);
  colors[1] = expand565(c1);

  if (c0 > c1)
  {
    colors[2] = ((2 * (colors[0] & 0xFF) + (colors[1] & 0xFF) + 1) / 3) |
                (((2 * ((colors[0] >> 8) & 0xFF) + ((colors[1] >> 8) & 0xFF) + 1) / 3) << 8) |
                (((2 * ((colors[0] >> 16) & 0xFF) + ((colors[1] >> 16) & 0xFF) + 1) / 3) << 16) | 0xFF000000;
    colors[3] = (((colors[0] & 0xFF) + 2 * (colors[1] & 0xFF) + 1) / 3) |
                ((((colors[0] >> 8) & 0xFF) + 2 * ((colors[1] >> 8) & 0xFF) + 1) / 3 << 8) |
                ((((colors[0] >> 16) & 0xFF) + 2 * ((colors[1] >> 16) & 0xFF) + 1) / 3 << 16) | 0xFF000000;
  }
  else
  {
    colors[2] = (((colors[0] & 0xFF) + (colors[1] & 0xFF)) / 2) |
                ((((colors[0] >> 8) & 0xFF) + ((colors[1] >> 8) & 0xFF)) / 2 << 8) |
                ((((colors[0] >> 16) & 0xFF) + ((colors[1] >> 16) & 0xFF)) / 2 << 16) | 0xFF000000;
    colors[3] = 0; // transparent
  }

  for (int i = 0; i < 16; ++i)
  {
    uint32_t idx = (indices >> (i * 2)) & 0x3;
    uint32_t c = colors[idx];
    out[i * 4 + 0] = c & 0xFF;         // R
    out[i * 4 + 1] = (c >> 8) & 0xFF;  // G
    out[i * 4 + 2] = (c >> 16) & 0xFF; // B
    out[i * 4 + 3] = (c >> 24) & 0xFF; // A
  }
}

// Decode one 4x4 BC4 (DXT4 single-channel) block into 16 values (0-255)
inline void decodeBc4Block(const uint8_t block[8], uint8_t out[16])
{
  uint8_t c0 = block[0];
  uint8_t c1 = block[1];
  uint64_t indices = 0;
  for (int i = 0; i < 6; ++i)
  {
    indices |= static_cast<uint64_t>(block[2 + i]) << (i * 8);
  }

  uint8_t values[8];
  values[0] = c0;
  values[1] = c1;

  if (c0 > c1)
  {
    for (int i = 1; i <= 6; ++i)
    {
      values[i + 1] = ((7 - i) * c0 + i * c1) / 7;
    }
  }
  else
  {
    for (int i = 1; i <= 4; ++i)
    {
      values[i + 1] = ((5 - i) * c0 + i * c1) / 5;
    }
    values[6] = 0;
    values[7] = 255;
  }

  for (int i = 0; i < 16; ++i)
  {
    uint32_t idx = (indices >> (i * 3)) & 0x7;
    out[i] = values[idx];
  }
}

}
