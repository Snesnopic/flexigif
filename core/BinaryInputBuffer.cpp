// //////////////////////////////////////////////////////////
// BinaryInputBuffer.cpp
// Copyright (c) 2011-2018 Stephan Brumme. All rights reserved.
// see https://create.stephan-brumme.com/disclaimer.html
//

#include "BinaryInputBuffer.hpp"

#include <cassert>
#include <fstream>

/// read from file
BinaryInputBuffer::BinaryInputBuffer(const std::string& filename)
: m_read(0),
  m_bitsLeft(0),
  m_bitBuffer(0),
  m_bitBufferSize(0),
  m_buffer()
{
  // open file
  std::ifstream stream(filename.c_str(), std::ios::in | std::ios::binary);
  if (!stream)
    return;

  // get file size
  stream.seekg(0, std::ios_base::end);
  const unsigned int size = stream.tellg();
  stream.seekg(0, std::ios_base::beg);

  // read entire file into memory
  m_buffer.resize(size);
  stream.read(reinterpret_cast<char*>(m_buffer.data()), size);

  // compute total number of bits
  m_bitsLeft = 8 * size;
}


/// get number of bytes read so far
unsigned int BinaryInputBuffer::getNumBytesRead() const
{
  return m_read;
}


/// get number of bits  still available
unsigned int BinaryInputBuffer::getNumBitsLeft() const
{
  return m_bitsLeft;
}


/// true, if no bits left
bool BinaryInputBuffer::empty() const
{
  return m_bitsLeft == 0;
}


/// take a look at the next bits without modifying the buffer
unsigned int BinaryInputBuffer::peekBits(const uint8_t numBits)
{
  assert(numBits <= 16);
  assert(numBits <= m_bitsLeft);

  // move 8 bits from stream to buffer
  while (m_bitBufferSize < numBits)
  {
    // get one byte from stream and add to internal buffer
    const unsigned int byte = getBufferedByte();
    m_bitBuffer       |= byte << m_bitBufferSize;
    m_bitBufferSize   += 8;
  }

  // return desired bits
  const unsigned int bitMask = (1 << numBits) - 1;
  return m_bitBuffer & bitMask;
}


/// get the next bits and increment buffer pointers/offsets
unsigned int BinaryInputBuffer::getBits(uint8_t numBits)
{
  const unsigned int result = peekBits(numBits);
  removeBits(numBits);
  return result;
}


/// get 8 bits
uint8_t BinaryInputBuffer::getByte()
{
  return getBits(8);
}


/// get a single bit
bool BinaryInputBuffer::getBool()
{
  return getBits(1) == 1;
}


/// increment buffer pointers/offsets
void BinaryInputBuffer::removeBits(uint8_t numBits)
{
  // if more bits needs to be removed than are actually available in the buffer
  if (m_bitBufferSize < numBits)
    peekBits(numBits);

  // adjust buffers and counters
  m_bitBuffer    >>= numBits;
  m_bitBufferSize -= numBits;
  m_bitsLeft      -= numBits;
}


/// simple I/O buffering, faster than C lib's built-in functions
uint8_t BinaryInputBuffer::getBufferedByte()
{
  if (m_read >= m_buffer.size())
    return 0;

  // return single byte and advance pointer
  return m_buffer[m_read++];
}


/// get a reference to the whole file buffer
const std::vector<uint8_t>& BinaryInputBuffer::getBuffer() const
{
  return m_buffer;
}
