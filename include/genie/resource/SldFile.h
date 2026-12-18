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

#ifndef GENIE_SLDFILE_H
#define GENIE_SLDFILE_H

#include <vector>
#include <memory>

#include "genie/file/IFile.h"
#include "SldFrame.h"
#include "SpriteFile.h"

namespace genie
{

class Logger;

class SldFile : public SpriteFile, public IFile
{
public:
  SldFile();
  ~SldFile() override;

  bool isSLD() const override
  {
    return true;
  }

  void loadAndRelease(const char *fileName) override;
  void unload() override;

  bool isLoaded() const
  {
    return loaded_;
  }

  uint16_t getFrameCount() const override;
  SldFramePtr getFrame(uint16_t frame = 0);

  std::string signature;
  uint16_t version = 0;
  uint16_t unknown1 = 0;
  uint32_t unknown3 = 0;

private:
  static Logger &log;

  bool loaded_ = false;

  uint16_t num_frames_ = 0;
  uint16_t header_size_ = 0;

  std::vector<SldFramePtr> frames_;

  void serializeObject() override;
  void loadFile();
};

typedef std::shared_ptr<SldFile> SldFilePtr;

}

#endif // GENIE_SLDFILE_H
