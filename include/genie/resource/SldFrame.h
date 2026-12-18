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

#ifndef GENIE_SLDFRAME_H
#define GENIE_SLDFRAME_H

#include "genie/file/ISerializable.h"

#include <cstdint>
#include <vector>
#include <memory>

namespace genie
{

struct SldLayer
{
  enum Type
  {
    Main,        // DXT1
    Shadow,      // DXT4 / BC4
    Damage,      // DXT1
    PlayerColor, // DXT4 / BC4
    Unknown
  } type = Main;

  int16_t offset_x = 0;
  int16_t offset_y = 0;
  uint16_t width = 0;
  uint16_t height = 0;

  uint8_t flags = 0;

  // Decompressed RGBA (or single channel for masks)
  // For main/damage: full RGBA
  // For shadow/playercolor: R channel only (or grayscale)
  std::vector<uint8_t> pixels;
  bool is_single_channel = false;
};

class Logger;

class SldFrame : protected ISerializable
{
public:
  size_t load(std::istream &istr, const SldFrame *previous_frame);

  uint16_t canvas_width = 0;
  uint16_t canvas_height = 0;
  int16_t hotspot_x = 0;
  int16_t hotspot_y = 0;
  uint8_t frame_type = 0; // bitfield
  uint16_t frame_index = 0;

  SldLayer main_layer_;
  SldLayer shadow_layer_;
  SldLayer damage_layer_;
  SldLayer player_color_layer_;

  const SldLayer *getMainLayer() const
  {
    return &main_layer_;
  }
  const SldLayer *getShadowLayer() const
  {
    return &shadow_layer_;
  }
  const SldLayer *getDamageLayer() const
  {
    return &damage_layer_;
  }
  const SldLayer *getPlayerColorLayer() const
  {
    return &player_color_layer_;
  }

private:
  static Logger &log;

  void serializeObject() override;
};

typedef std::shared_ptr<SldFrame> SldFramePtr;

}

#endif // GENIE_SLDFRAME_H
