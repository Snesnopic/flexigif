// //////////////////////////////////////////////////////////
// LzwEncoder.cpp
// Copyright (c) 2018 Stephan Brumme. All rights reserved.
// see https://create.stephan-brumme.com/flexigif-lossless-gif-lzw-optimization/

// Nayuki implemented a similar encoder in Java two years earlier:
// https://www.nayuki.io/page/gif-optimizer-java
// (albeit much slower and without non-greedy parsing)

#include "LzwEncoder.h"
#include <iostream>
#include <cassert>

// local stuff
namespace
{
  /// indicates an invalid entry in the dictionary
  const short Unknown = -1;
}

/// set uncompressed data
LzwEncoder::LzwEncoder(const RawData& data)
  : m_data(data),
  m_dictionary(),
  m_dictSize(0)
{
  m_best.resize(m_data.size() + 1);
}


/// add string at m_data[from...from+length] to the dictionary and return its code
short LzwEncoder::addCode(unsigned int from, unsigned int length)
{
  // first literal
  short prevCode = m_data[from++];
  // walk through dictionary in order to find the code for the matching without the last byte
  length--;
  for (unsigned int i = 1; i < length; i++)
  {
    auto oneByte = m_data[from++];
    prevCode = m_dictionary[prevCode][oneByte];
  }

  // the new string is a known code plus a new byte (the last one)
  if (from < m_data.size())
  {
    auto lastByte = m_data[from];
    // insert at the end of the dictionary
    if (m_dictSize < MaxDictionary)
      m_dictionary[prevCode][lastByte] = m_dictSize++;
  }

  return prevCode;
}


/// return length of longest match, beginning at m_data[from], limited to maxLength
unsigned int LzwEncoder::findMatch(unsigned int from, unsigned int maxLength)
{
  short code = m_data[from++];
  for (unsigned int length = 1; length < maxLength; length++)
  {
    auto oneByte = m_data[from++];
    code = m_dictionary[code][oneByte];
    // no continuation => return number of matching byte
    if (code == Unknown)
      return length;
  }
  // matched all the way (quite unlikely, but possible)
  return maxLength;
}


/// no compression at all, use only predefined codes
/** not optimized for speed ! **/
LzwEncoder::BitStream LzwEncoder::getUncompressed(unsigned int minCodeSize, unsigned int maxCodeSize, bool isFinal) const
{
  // black/white image need minCodeSize=2 (see spec)
  if (minCodeSize == 1)
    minCodeSize = 2;

  assert(minCodeSize >=  2);
  assert(maxCodeSize <= 12);
  assert(minCodeSize <  maxCodeSize);

  // special codes
  const unsigned int clear       = 1 << minCodeSize;
  const unsigned int endOfStream = clear + 1;

  // clear dictionary / restart encoding
  const unsigned int restartWhen = clear * 2 - 1;

  unsigned int biggestCodeUsed = endOfStream;

  BitStream result;
  // rough estimate of output bits (avoids too frequent reallocations)
  result.reserve(m_data.size() * 10 / minCodeSize);

  // process all bytes
  for (size_t i = 0; i < m_data.size(); i++)
  {
    unsigned char numBits = getMinBits(biggestCodeUsed);
    add(result, m_data[i], numBits);
    biggestCodeUsed++;

    // restart ?
    if (getMinBits(biggestCodeUsed+1) == maxCodeSize)
    {
      add(result, clear, numBits);
      biggestCodeUsed = endOfStream;
    }
  }

  // done
  unsigned char numBits = getMinBits(biggestCodeUsed);
  if (isFinal)
    add(result, endOfStream, numBits);
  else
    add(result, clear,       numBits);

  return result;
}


/// optimize a single block and update results in m_best
LzwEncoder::BitStream LzwEncoder::optimizePartial(unsigned int from, unsigned int maxLength, bool emitBitStream, bool isFinal, OptimizationSettings optimize)
{
  unsigned int length = (unsigned int)m_best.size() - from;
  if (length > maxLength+1 && maxLength != 0)
    length = maxLength+1;

  BitStream result;
  if (emitBitStream)
    result.reserve(length * MaxCodeLength);

  // special codes
  const unsigned int clear       = 1 << optimize.minCodeSize;
  const unsigned int endOfStream = clear + 1;

  // initialize dictionary
  std::array<short, 256> children;
  children.fill(Unknown);
  m_dictionary.resize(MaxDictionary);
  for (auto i = 0; i < MaxDictionary; i++)
    m_dictionary[i] = children;
  m_dictSize = endOfStream + 1;

  // initialize counters
  unsigned int bits   = 0;
  unsigned int tokens = 0;

  // if positive then it represents how many bytes are still covered by the current match (zero => find next match)
  int          isMatching  = 1;
  // total length of the current match
  unsigned int matchLength = 1;

  // bits per code
  unsigned char numBits = getMinBits(m_dictSize);

  // process input
  unsigned int lastPos = from + length - 1;
  for (unsigned int i = from; i <= lastPos; i++)
  {
    // need new match ?
    if (isMatching == 0)
    {
      // if blocks become too large then it's quite unlikely to find a better compression
      if (optimize.maxDictionary > 0 && m_dictSize >= optimize.maxDictionary)
        break; // some broken decoders can't handle a full dictionary, too
      if (optimize.maxTokens     > 0 && tokens     >= optimize.maxTokens)
        break;

      // need one more bit per code ?
      if (m_dictSize < MaxDictionary)
      {
        auto threshold = m_dictSize - 1;
        // detect powerOfTwo (see https://bits.stephan-brumme.com/isPowerOfTwo.html )
        if ((threshold & (threshold - 1)) == 0 && numBits < MaxCodeLength) // but never use more than 12 bits
          numBits++;
      }

      // counters
      bits += numBits;
      tokens++;

      // update dictionary
      auto code = addCode(i - matchLength, matchLength + 1);
      if (emitBitStream)
        add(result, code, numBits);

      // total number of bytes left in the current block
      auto remaining = (length-1) + from - i;
      if (remaining > 0)
      {
        // find longest match (greedy)
        matchLength = findMatch(i, remaining);

        // non-greedy lookahead
        bool tryNonGreedy = optimize.nongreedy > 0;
        // doesn't make sense at the end of the block
        if (i + matchLength + 4 >= m_data.size())
          tryNonGreedy = false;

        // don't split long runs of the same pixels
        if (tryNonGreedy && !optimize.splitRuns)
        {
          // cheap check of first and last byte
          auto lastMatchByte = matchLength - 1;
          bool allTheSame = m_data[i] == m_data[i + lastMatchByte];
          // and the rest of them until a mismatch is found
          for (unsigned int scan = 1; scan + 1 < lastMatchByte && allTheSame; scan++)
            allTheSame = (m_data[i] == m_data[i + scan]);
          // all pixels are identical ?
          if (allTheSame)
            tryNonGreedy = false;
        }

        // okay, let's waste a few CPU cycles ...
        if (tryNonGreedy)
        {
          // find greedy match
          auto second = findMatch(i + matchLength, remaining - matchLength);

          // sum of the next two greedy matches
          auto best   = matchLength + second;

          // length of currently best greedy/non-greedy match when considering the next (greedy) match
          auto choice = matchLength;
          // try all non-greedy matches
          auto minMatch = optimize.nongreedy;
          for (auto scan = matchLength - minMatch; scan >= minMatch; scan--)
          {
            // greedy match of everything that follows
            auto followedBy = findMatch(i + scan, remaining - scan);
            // shorter ?
            if (best + optimize.minImprovement < scan + followedBy)
            {
              best   = scan + followedBy;
              choice = scan;
            }
          }

          // shorter sequence than greedy match ?
          if (choice != matchLength)
          {
            if (emitBitStream && optimize.verbose)
              std::cout << "use non-greedy @ " << i << "\tbefore " << matchLength << "+" << second
                                                    << "\t=> +" << (best - (matchLength + second))
                                                    << "\tnow " << choice << "+" << (best - choice) << std::endl;

            matchLength = choice;
          }
        }

        isMatching = matchLength;
      }
    }

    // next byte
    isMatching--;

    // don't update m_best if no block optimization started at the current slot
    if (i < lastPos && m_best[i].totalBits == 0)
      continue;
    //if (lastPos > 100 && i > 0 && i < 5)
      //continue;
    //if (optimize.minTokens > 0 && tokens < optimize.minTokens)
      //continue;

    // store information
    auto add = numBits; // clear / endofstream
    auto threshold = m_dictSize - 1;
    if ((threshold & (threshold - 1)) == 0 && numBits < MaxCodeLength)
      add++;

    bool isPartial = (isMatching == matchLength - 1);
    // current token
    if (!isPartial)
    {
      add += numBits;

      // workaround for last block
      if (isFinal && i + 2 >= lastPos)
        add -= numBits;
    }

    auto trueBits  = add + bits;
    auto totalBits = trueBits + m_best[i].totalBits;
    long long diff = (long long)totalBits - m_best[from].totalBits;

    // first path or a better path ?
    if (m_best[from].totalBits == 0 || diff < 0)
    {
      m_best[from].bits      = trueBits;
      m_best[from].totalBits = totalBits;
      m_best[from].length    = i - from;
      m_best[from].tokens    = tokens;
      m_best[from].partial   = isPartial;
    }
  }

  // done
  if (emitBitStream)
  {
    // end of block
    numBits = getMinBits(m_dictSize - 1);
    add(result, isFinal ? endOfStream : clear, numBits);
  }

  return result;
}


/// determine best block boundaries based on results of optimizePartial() and call merge()
LzwEncoder::BitStream LzwEncoder::optimize(OptimizationSettings optimize)
{
  // find shortest path
  unsigned int pos = 0;
  std::vector<unsigned int> restarts;
  while (m_best[pos].length > 0)
  {
    auto length = m_best[pos].length;
    pos += length;
    restarts.push_back(pos);
  }

  // LZW compress along the shortest path
  return merge(restarts, optimize);
}


/// optimize if block boundaries are known
LzwEncoder::BitStream LzwEncoder::merge(std::vector<unsigned int> restarts, OptimizationSettings optimize)
{
  // final result
  BitStream result;

  // optional: prepend clear code
  if (optimize.startWithClearCode)
  {
    // it's 2^minCodeSize which is a bunch of zeros followed by a one
    for (unsigned int i = 0; i < optimize.minCodeSize; i++)
      result.push_back(false);
    result.push_back(true);
  }

  // check number of restarts
  if (restarts.empty())
    return result;
  if (restarts.back() < m_data.size())
    restarts.push_back((unsigned int)m_data.size());

  // statistics
  std::vector<unsigned int> sizes;
  unsigned int totalSize = 0;

  unsigned int pos = 0;
  for (size_t i = 0; i < restarts.size(); i++)
  {
    bool isFinal = (i == restarts.size() - 1);
    auto length = restarts[i] - pos;

    // compute current block
    auto block = optimizePartial(pos, length, true, isFinal, optimize);
    // add to previous stuff
    result.insert(result.end(), block.begin(), block.end());

    unsigned int current = (unsigned int)block.size();
    sizes.push_back(current);
    totalSize += current;

    pos = restarts[i];
  }

  if (optimize.verbose)
    std::cout << "finished, now " << result.size() << " bits = " << (result.size() + 7) / 8 << " bytes" << std::endl;

  pos = 0;
  unsigned int sumSizes = 0;
  for (size_t i = 0; i < sizes.size(); i++)
  {
    if (optimize.verbose)
      std::cout << "cost @ " << pos << " \t=> bits=" << sizes[i] << " \tpixels=" << m_best[pos].length << "\ttokens=" << m_best[pos].tokens
                << "\testimated_bits=" << m_best[pos].bits << " " << (m_best[pos].bits == sizes[i] ? "" : "~") << (m_best[pos].partial ? "\tlast match is partial" : "") << std::endl;
    sumSizes += sizes[i];
    pos       = restarts[i];
  }

  return result;
}


/// add bits to BitStream
void LzwEncoder::add(BitStream& stream, unsigned int token, unsigned char numBits)
{
  while (numBits-- > 0)
  {
    stream.push_back((token & 1) != 0);
    token >>= 1;
  }
}


/// get minimum number of bits to represent token
unsigned char LzwEncoder::getMinBits(unsigned int token)
{
  unsigned char result = 0;
  do
  {
    token >>= 1;
    result++;
  } while (token != 0);

  return result;
}
