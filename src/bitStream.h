
#pragma once

#include "byteStream.h"


class OBitStream {
public:
  OBitStream(OByteStream &_byteStream) : m_byteStream(_byteStream), m_nextByte(0), m_freeBits(8) {}

  ~OBitStream() {}

  template<typename T>
  void addBit(const T _bit) {
    m_nextByte = (m_nextByte << 1) | uint8_t(_bit & T(1));
    if (!--m_freeBits) {
      m_byteStream.put(m_nextByte);
      m_freeBits = 8;
    }
  }

  template<typename T>
  void addBits(const T _pattern, const size_t _num) {
    size_t n = _num;
    if (n >= (size_t) m_freeBits) {
      // fill current byte and write out
      if (m_freeBits < 8) {
        n -= m_freeBits;
        m_nextByte <<= m_freeBits;
        m_nextByte += uint8_t((_pattern >> n) & T((1 << m_freeBits) - 1));
        m_freeBits = 8;
        m_byteStream.put(m_nextByte);
      }
      // write out full bytes
      while (n >= 8) {
        n -= 8;
        m_byteStream.put(uint8_t((_pattern >> n) & T(255)));
      }
    }
    if (n) {
      // add bits to current byte
      m_nextByte <<= n;
      m_nextByte += uint8_t(_pattern & T((1 << n) - 1));
      m_freeBits -= uint8_t(n);
    }
  }

  void flush() {
    if (m_freeBits < 8) {
      addBits(0, m_freeBits);
    }
  }

private:
  OByteStream &m_byteStream;
  uint8_t m_nextByte;
  uint8_t m_freeBits;
};


class IBitStream {
public:
  IBitStream(IByteStream &_byteStream) : m_byteStream(_byteStream), m_currByte(0), m_availBits(0) {}

  ~IBitStream() {}

  template<typename T = std::uint8_t>
  T getBit() {
    if (!m_availBits) {
      m_currByte = m_byteStream.get();
      m_availBits = 8;
    }
    return T((m_currByte >> --m_availBits) & 1);
  }

  template<typename T>
  T getBits(const std::size_t _num) {
    T v = T(0);
    size_t n = _num;
    if (n >= (size_t) m_availBits) {
      if (m_availBits) {
        // add remaining bits of current byte
        v += T(m_currByte & uint8_t((1 << m_availBits) - 1));
        n -= m_availBits;
        m_availBits = 0;
      }
      // read full bytes
      for (; n >= 8; n -= 8) {
        v <<= 8;
        v += T(m_byteStream.get());
      }
    }
    if (n) {
      // read next byte
      if (!m_availBits) {
        m_currByte = m_byteStream.get();
        m_availBits = 8;
      }
      m_availBits -= uint8_t(n);
      v <<= n;
      v += T((m_currByte >> m_availBits) & uint8_t((1 << n) - 1));
    }
    return v;
  }

  void flush() {
    if (m_availBits) {
      if (getBits<int>(m_availBits)) {
        ERROR("Filling bits have incorrect values.");
      }
    }
  }

private:
  IByteStream &m_byteStream;
  uint8_t m_currByte;
  uint8_t m_availBits;
};
