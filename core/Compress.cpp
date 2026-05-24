// //////////////////////////////////////////////////////////
// Compress.cpp
// Copyright (c) 2018 Stephan Brumme. All rights reserved.
// see https://create.stephan-brumme.com/smallzwflexigif-lossless-gif-lzw-optimization/
//

// I couldn't find a proper spec of the .Z file format
// my code is loosely based on GZIP's LZW implementation
// https://research.cs.wisc.edu/wpis/examples/pcca/gzip/gzip.c
// other resources:
// https://wiki.wxwidgets.org/Development:_Z_File_Format
// https://www.ioccc.org/2015/mills2/hint.html
//

#include "Compress.hpp"
#include "LzwDecoder.hpp"
#include <fstream>
#include <stdexcept>

#ifdef  ALLOW_VERBOSE
#include <iostream>
#include <iomanip>
#endif


/// load file
Compress::Compress(const std::string& filename, bool loadAsUncompressedIfWrongMagicBytes, bool verbose)
: m_settings(0),
  m_input(filename),
  m_data(),
  m_verbose(verbose)
{
  try
  {
    if (m_input.empty())
      throw std::runtime_error("file not found or empty");

    // check magic bytes
    bool isZ = (m_input.getByte() == MagicByte1);
    isZ     |= (m_input.getByte() == MagicByte2);

    // has proper magic bytes ?
    if (isZ)
    {
      // compression settings
      m_settings = m_input.getByte();
      // default format is "block mode", where the highest bit is set
      if ((m_settings & 0x80) == 0)
        throw std::runtime_error("only .Z block mode supported");
      // unused bits, must be zero
      if ((m_settings & 0x60) != 0)
        throw std::runtime_error("unknown .Z format flag found");

      // maximum bits per LZW code, almost always 16
      uint8_t maxBits = m_settings & 0x1F;

      // get filesize from the loaded buffer size
      unsigned int filesize = m_input.getBuffer().size();
      unsigned int expected = 3 * filesize; // crude heuristic for size of uncompressed data

      // and decompress !
      LzwDecoder lzw(m_input, false, 8, maxBits, expected, m_verbose);
      m_data = lzw.getBytes();
    }
    else
    {
      // should it have a .Z file ?
      if (!loadAsUncompressedIfWrongMagicBytes)
        throw std::runtime_error("file is not a .Z compressed file (magic bytes don't match)");

      // just read from the already loaded memory buffer!
      m_data = m_input.getBuffer();
    }
  }
  catch (const std::exception& e)
  {
#ifdef ALLOW_VERBOSE
    std::cout << "ERROR: " << e.what() << std::endl;
#endif
  }
}


/// replace LZW data with optimized data and write to disk
unsigned int Compress::writeOptimized(const std::string& filename, const std::vector<bool>& bits)
{
  std::ofstream file(filename.c_str(), std::ios::out | std::ios::binary);
  // write magic bytes
  file.put((char)MagicByte1);
  file.put((char)MagicByte2);
  // and settings
  file.put((char)m_settings);

  unsigned int pos = 0;
  // merge single bits, write to disk
  while (pos < bits.size())
  {
    // create one byte
    uint8_t oneByte = 0;
    for (uint8_t bit = 0; bit < 8; bit++, pos++)
      if (pos < bits.size() && bits[pos])
        oneByte |= 1 << bit;

    // and write to disk
    file << oneByte;
  }

  // and we're done
  unsigned int filesize = (unsigned int)file.tellp();
  file.close();
  return filesize;
}


/// get uncompressed contents
const Compress::Bytes& Compress::getData() const
{
  return m_data;
}


/// for debugging only: save uncompressed data
bool Compress::dump(const std::string& filename) const
{
  std::ofstream file(filename.c_str(), std::ios::out | std::ios::binary);
  file.write(reinterpret_cast<const char*>(m_data.data()), m_data.size());
  return file.good();
}
