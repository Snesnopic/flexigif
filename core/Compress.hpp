// //////////////////////////////////////////////////////////
// Compress.h
// Copyright (c) 2018 Stephan Brumme. All rights reserved.
// see https://create.stephan-brumme.com/flexigif-lossless-gif-lzw-optimization/
//

#ifndef FLEXIGIF_COMPRESS_HPP
#define FLEXIGIF_COMPRESS_HPP

#include "BinaryInputBuffer.hpp"

#include <vector>
#include <string>
#include <cstdint>

/// decode a .Z compressed file (created by the old compress unix tool)
/** errors throw an exception (std::runtime_error) **/
class Compress
{
public:
  // -------------------- data types --------------------
  /// a continuous block of bytes
  typedef std::vector<uint8_t> Bytes;

  // -------------------- methods --------------------
  /// load file
  explicit Compress(const std::string& filename, bool loadAsUncompressedIfWrongMagicBytes = false, bool verbose = false);

  /// replace LZW data with optimized data and write to disk
  unsigned int writeOptimized(const std::string& filename, const std::vector<bool>& bits);

  /// get uncompressed contents
  const Bytes& getData() const;

  /// for debugging only: save uncompressed data
  bool dump(const std::string& filename) const;

private:
  /// first two bytes of every .Z file
  enum
  {
    MagicByte1 = 0x1F,
    MagicByte2 = 0x9D
  };

  /// settings of the original file (third byte of that file)
  uint8_t           m_settings;

  /// simple wrapper to read file bit-wise
  BinaryInputBuffer m_input;
  /// uncompressed bytes
  Bytes             m_data;
  /// show debug output
  bool              m_verbose;
};
#endif //FLEXIGIF_COMPRESS_HPP