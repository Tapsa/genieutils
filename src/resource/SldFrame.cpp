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

#include "genie/resource/SldFrame.h"

#include "genie/util/Logger.h"
#include "genie/resource/DxtDecoder.h"

namespace genie
{

Logger &SldFrame::log = Logger::getLogger("genie.SldFrame");

size_t SldFrame::load(std::istream &istr, const SldFrame *previous_frame)
{
  setIStream(istr);
  setOperation(OP_READ);

  serialize<uint16_t>(canvas_width);
  serialize<uint16_t>(canvas_height);
  serialize<int16_t>(hotspot_x);
  serialize<int16_t>(hotspot_y);
  serialize<uint8_t>(frame_type);
  uint8_t frame_unknown;
  serialize<uint8_t>(frame_unknown);
  serialize<uint16_t>(frame_index);

  auto readLayer = [&](SldLayer::Type type, bool isDxt1, bool hasOffsets)
  {
    const auto layer_start = tellg();

    uint32_t content_length = 0;
    serialize<uint32_t>(content_length);
    if (content_length < 4 || content_length > 32 * 1024 * 1024)
    {
      log.error("Bad content_length %u at frame %u", content_length, frame_index);
      return SldLayer{};
    }

    SldLayer layer;
    layer.type = type;
    layer.is_single_channel = !isDxt1;

    if (hasOffsets)
    {
      uint16_t x1, y1, x2, y2;
      serialize<uint16_t>(x1);
      serialize<uint16_t>(y1);
      serialize<uint16_t>(x2);
      serialize<uint16_t>(y2);
      serialize<uint8_t>(layer.flags);
      uint8_t unknown;
      serialize<uint8_t>(unknown);

      layer.offset_x = static_cast<int16_t>(x1);
      layer.offset_y = static_cast<int16_t>(y1);
      layer.width = x2 - x1;
      layer.height = y2 - y1;
    }
    else
    {
      // Mask layers have a shorter header and reuse main layer size
      serialize<uint8_t>(layer.flags);
      uint8_t unknown;
      serialize<uint8_t>(unknown);
      // Size is taken from the main layer (caller must set it)
      layer.width = canvas_width; // fallback
      layer.height = canvas_height;
    }

    if (layer.width == 0 || layer.height == 0)
    {
      // Skip remaining data
      istr.seekg(layer_start + static_cast<std::streamoff>(content_length - 4));
      return SldLayer{};
    }

    // Command array
    uint16_t command_count = 0;
    serialize<uint16_t>(command_count);
    std::vector<std::pair<uint8_t, uint8_t>> commands(command_count);
    for (uint16_t c = 0; c < command_count; ++c)
    {
      serialize<uint8_t>(commands[c].first);  // skipped blocks
      serialize<uint8_t>(commands[c].second); // draw blocks
    }

    // Count total blocks to draw
    size_t total_draw_blocks = 0;
    for (const auto &cmd : commands)
    {
      total_draw_blocks += cmd.second;
    }

    // Read compressed blocks
    std::vector<uint8_t> compressed_blocks;
    if (total_draw_blocks > 0)
    {
      serialize<uint8_t>(compressed_blocks, total_draw_blocks * 8);
    }

    // Allocate output buffer (RGBA or single-channel)
    const size_t pixel_count = static_cast<size_t>(layer.width) * layer.height;
    layer.pixels.resize(isDxt1 ? pixel_count * 4 : pixel_count);
    std::fill(layer.pixels.begin(), layer.pixels.end(), 0);

    const bool reuse = (layer.flags & 0x80) != 0;
    const SldLayer *prev_layer = nullptr;
    if (reuse && previous_frame)
    {
      switch (type)
      {
        case SldLayer::Main:        prev_layer = previous_frame->getMainLayer(); break;
        case SldLayer::Shadow:      prev_layer = previous_frame->getShadowLayer(); break;
        case SldLayer::Damage:      prev_layer = previous_frame->getDamageLayer(); break;
        case SldLayer::PlayerColor: prev_layer = previous_frame->getPlayerColorLayer(); break;
        default:                    break;
      }

      if (prev_layer && prev_layer->pixels.empty())
      {
        prev_layer = nullptr;
      }
    }

    // Walk commands and place blocks
    const int channels = isDxt1 ? 4 : 1;
    const int blocks_x = (layer.width + 3) / 4;
    const int blocks_y = (layer.height + 3) / 4;

    int block_x = 0;
    int block_y = 0;
    size_t block_index = 0;
    for (const auto &cmd : commands)
    {
      // Skip
      for (int s = 0; s < cmd.first; ++s)
      {
        if (reuse && prev_layer)
        {
          // Canvas position of this block in the current layer
          const int canvas_x = layer.offset_x + block_x * 4;
          const int canvas_y = layer.offset_y + block_y * 4;

          // Corresponding location inside the previous layer
          const int prev_x = canvas_x - prev_layer->offset_x;
          const int prev_y = canvas_y - prev_layer->offset_y;

          if (prev_x >= 0 && prev_y >= 0 && prev_x + 4 <= prev_layer->width && prev_y + 4 <= prev_layer->height)
          {
            for (int py = 0; py < 4; ++py)
            {
              const int sy = prev_y + py;
              const int dy = block_y * 4 + py;
              if (sy < 0 || dy < 0)
              {
                continue;
              }

              for (int px = 0; px < 4; ++px)
              {
                const int sx = prev_x + px;
                const int dx = block_x * 4 + px;
                if (sx < 0 || dx < 0)
                {
                  continue;
                }

                const size_t src_off = static_cast<size_t>(sy * prev_layer->width + sx) * channels;
                const size_t dst_off = static_cast<size_t>(dy * layer.width + dx) * channels;
                if (src_off + channels <= prev_layer->pixels.size() && dst_off + channels <= layer.pixels.size())
                {
                  std::memcpy(&layer.pixels[dst_off], &prev_layer->pixels[src_off], channels);
                }
              }
            }
          }
        }

        ++block_x;
        if (block_x >= blocks_x)
        {
          block_x = 0;
          ++block_y;
        }

        if (block_y >= blocks_y)
        {
          break;
        }
      }

      // Draw
      for (int d = 0; d < cmd.second && block_index < total_draw_blocks; ++d)
      {
        if (block_y >= blocks_y)
        {
          break;
        }

        const uint8_t *src = &compressed_blocks[block_index * 8];

        if (isDxt1)
        {
          uint8_t decoded[64];
          decodeDxt1Block(src, decoded);

          for (int py = 0; py < 4; ++py)
          {
            for (int px = 0; px < 4; ++px)
            {
              const int dx = block_x * 4 + px;
              const int dy = block_y * 4 + py;
              if (dx >= layer.width || dy >= layer.height)
              {
                continue;
              }
              const size_t dst = (dy * layer.width + dx) * 4;
              const size_t src_off = (py * 4 + px) * 4;
              std::memcpy(&layer.pixels[dst], &decoded[src_off], 4);
            }
          }
        }
        else
        {
          uint8_t decoded[16];
          decodeBc4Block(src, decoded);

          for (int py = 0; py < 4; ++py)
          {
            for (int px = 0; px < 4; ++px)
            {
              const int dx = block_x * 4 + px;
              const int dy = block_y * 4 + py;
              if (dx >= layer.width || dy >= layer.height)
              {
                continue;
              }
              const size_t dst = dy * layer.width + dx;
              layer.pixels[dst] = decoded[py * 4 + px];
            }
          }
        }

        ++block_index;
        ++block_x;
        if (block_x >= blocks_x)
        {
          block_x = 0;
          ++block_y;
        }
      }
    }

    const auto aligned_end = layer_start + static_cast<std::streamoff>((content_length + 3) & ~3);
    istr.seekg(aligned_end);

    return layer;
  };

  if (frame_type & 0x01)
  {
    main_layer_ = std::move(readLayer(SldLayer::Main, true, true));
  }

  if (frame_type & 0x02)
  {
    shadow_layer_ = std::move(readLayer(SldLayer::Shadow, false, true));
  }

  if (frame_type & 0x04)
  {
    const auto layer_start = tellg();
    uint32_t content_length = 0;
    serialize<uint32_t>(content_length);
    if (content_length >= 4 && content_length < 32 * 1024 * 1024)
    {
      const auto aligned_end = layer_start + static_cast<std::streamoff>((content_length + 3) & ~3);
      istr.seekg(aligned_end);
    }
    else
    {
      log.error("Bad content_length %u at frame %u", content_length, frame_index);
      return 0;
    }
  }

  if (frame_type & 0x08)
  {
    damage_layer_ = std::move(readLayer(SldLayer::Damage, true, false));
  }

  if (frame_type & 0x10)
  {
    player_color_layer_ = std::move(readLayer(SldLayer::PlayerColor, false, false));
  }

  size_t main_memory = sizeof(SldLayer) + main_layer_.pixels.capacity() * sizeof(uint8_t);
  size_t shadow_memory = sizeof(SldLayer) + shadow_layer_.pixels.capacity() * sizeof(uint8_t);
  size_t damage_memory = sizeof(SldLayer) + damage_layer_.pixels.capacity() * sizeof(uint8_t);
  size_t player_color_memory = sizeof(SldLayer) + player_color_layer_.pixels.capacity() * sizeof(uint8_t);
  return sizeof(SldFrame) + main_memory + shadow_memory + damage_memory + player_color_memory;
}

void SldFrame::serializeObject()
{
}

}
