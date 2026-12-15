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

#include "genie/resource/SldFile.h"

#include <cstring>
#include <stdexcept>

#include "genie/util/Logger.h"

namespace genie
{

Logger &SldFile::log = Logger::getLogger("genie.SldFile");

//------------------------------------------------------------------------------
SldFile::SldFile() : IFile()
{
}

//------------------------------------------------------------------------------
SldFile::~SldFile()
{
}

//------------------------------------------------------------------------------
void SldFile::serializeObject(void)
{
  if (isOperation(OP_READ) && !loaded_)
  {
    loadFile();
  }
}

//------------------------------------------------------------------------------
void SldFile::loadFile()
{
  std::istream &istr = *getIStream();

  // Read header
  serialize(signature, 4);
  if (signature != "SLDX")
  {
    throw std::runtime_error("Not an SLD file");
  }

  serialize<uint16_t>(version);
  serialize<uint16_t>(num_frames_);
  serialize<uint16_t>(unknown1);
  serialize<uint16_t>(header_size_);
  serialize<uint32_t>(unknown3);
  getIStream()->seekg(header_size_, std::ios::beg);

  frames_.resize(num_frames_);
  size_in_memory_ = sizeof(SldFile);

  SldFramePtr previous_frame;
  for (uint16_t f = 0; f < num_frames_; ++f)
  {
    frames_[f] = std::make_shared<SldFrame>();
    size_in_memory_ += frames_[f]->load(*getIStream(), previous_frame.get());
    previous_frame = frames_[f];
  }

  loaded_ = true;
}

//------------------------------------------------------------------------------
void genie::SldFile::loadAndRelease(char const *fileName)
{
  load(fileName);
  freelock();
}

//------------------------------------------------------------------------------
void genie::SldFile::unload()
{
  if (!loaded_)
  {
    log.warn("Trying to unload a not loaded sldfile!");
  }

  frames_.clear();
  num_frames_ = 0;

  loaded_ = false;
}

//------------------------------------------------------------------------------
uint16_t genie::SldFile::getFrameCount() const
{
  return static_cast<uint16_t>(frames_.size());
}

//------------------------------------------------------------------------------
SldFramePtr SldFile::getFrame(uint16_t frame)
{
  if (frame >= frames_.size())
  {
    if (!loaded_)
    {
      readObject(*getIStream());
      return getFrame(frame);
    }
    throw std::out_of_range("SldFile::getFrame()");
  }
  return frames_[frame];
}

}
