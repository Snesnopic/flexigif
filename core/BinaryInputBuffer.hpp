// //////////////////////////////////////////////////////////
// BinaryInputBuffer.h
// Copyright (c) 2011-2018 Stephan Brumme. All rights reserved.
// see https://create.stephan-brumme.com/disclaimer.html
//

#ifndef FLEXIGIF_BINARYINPUTBUFFER_HPP
#define FLEXIGIF_BINARYINPUTBUFFER_HPP

#include <string>
#include <vector>
#include <cstdint>

/// read a file bit-wise
class BinaryInputBuffer
{
public:
  /// read from file
  explicit BinaryInputBuffer(const std::string& filename);

  /// get number of bytes read so far
  [[nodiscard]] unsigned int   getNumBytesRead() const;
  /// get number of bits  still available
  [[nodiscard]] unsigned int   getNumBitsLeft()  const;
  /// true, if no bits left
  [[nodiscard]] bool           empty()           const;

  /// take a look at the next bits without advancing the file pointer
  unsigned int   peekBits  (uint8_t numBits); // at most 16 bits
  /// increment buffer pointers/offsets
  void           removeBits(uint8_t numBits); // at most 16 bits
  /// get the next bits and increment buffer pointers/offsets
  unsigned int   getBits   (uint8_t numBits); // at most 16 bits
  /// get 8 bits
  uint8_t        getByte();
  /// get a single bit
  bool           getBool();

  /// get a reference to the whole file buffer
  [[nodiscard]] const std::vector<uint8_t>& getBuffer() const;

private:
  /// simple I/O buffering, faster than C lib's built-in functions
  uint8_t        getBufferedByte();

  /// total number of bytes read so far
  unsigned int  m_read;
  /// total bits left (initially, it's 8*m_size)
  unsigned int  m_bitsLeft;
  /// store bits until next byte boundary
  unsigned int  m_bitBuffer;
  /// number of valid bits in _bitBuffer
  uint8_t       m_bitBufferSize;

  /// the whole file is loaded into memory for absolute speed and thread safety
  std::vector<uint8_t> m_buffer;
};

#endif //FLEXIGIF_BINARYINPUTBUFFER_HPP