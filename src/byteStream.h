
#pragma once

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "common.h"


class OByteStream {
public:
  OByteStream(const std::size_t _bufferSize = (1 << 16)) : m_os(nullptr), m_bufferSize(_bufferSize), m_nextPos(0), m_writtenBytes(0), m_buffer(new uint8_t[m_bufferSize]) {
    if (!m_bufferSize) {
      ERROR("Invalid buffer size.");
    }
    if (!m_buffer) {
      ERROR("Invalid buffer.");
    }
  }

  OByteStream(std::ostream &_os, const std::size_t _bufferSize = (1 << 16)) : OByteStream(_bufferSize) { init(_os); }

  ~OByteStream() {}

  void init(std::ostream &_os) {
    xWriteOut();
    if (!_os || !_os.good()) {
      ERROR("Invalid output stream.");
    }
    m_os = &_os;
    m_writtenBytes = 0;
  }

  size_t uninit() {
    xWriteOut();
    size_t bytes = bytesWritten();
    m_os = nullptr;
    m_writtenBytes = 0;
    return bytes;
  }

  void put(const uint8_t _byte) {
    m_buffer[m_nextPos++] = _byte;
    if (m_nextPos == m_bufferSize) {
      xWriteOut();
    }
  }

  size_t bytesWritten() const { return m_writtenBytes + m_nextPos; }

private:
  void xWriteOut() {
    if (m_nextPos) {
      if (!m_os) {
        ERROR("Output stream pointer is null.");
      }
      m_os->write(reinterpret_cast<const char *>(m_buffer), m_nextPos);
      m_os->flush();
      if (!(*m_os) || !m_os->good()) {
        ERROR("Could not write to output stream.");
      }
      m_writtenBytes += m_nextPos;
      m_nextPos = 0;
    }
  }

private:
  std::ostream *m_os;
  const size_t m_bufferSize;
  size_t m_nextPos;
  size_t m_writtenBytes;
  uint8_t *m_buffer;
};


class IByteStream {
public:
  IByteStream(const std::size_t _bufferSize = (1 << 16)) : m_is(nullptr), m_bufferSize(_bufferSize), m_fullness(0), m_readPos(0), m_bytesRead(0), m_buffer(new uint8_t[m_bufferSize]) {
    if (!m_bufferSize) {
      ERROR("Invalid buffer size.");
    }
    if (!m_buffer) {
      ERROR("Invalid buffer.");
    }
  }

  IByteStream(std::istream &_is, const std::size_t _bufferSize = (1 << 16)) : IByteStream(_bufferSize) { init(_is); }

  ~IByteStream() {}

  void init(std::istream &_is) {
    xRewind();
    if (!_is || !_is.good()) {
      ERROR("Invalid input stream.");
    }
    m_is = &_is;
    m_fullness = 0;
    m_readPos = 0;
    m_bytesRead = 0;
  }

  size_t uninit() {
    xRewind();
    size_t bytes = bytesRead();
    m_is = nullptr;
    m_fullness = 0;
    m_readPos = 0;
    m_bytesRead = 0;
    return bytes;
  }

  std::uint8_t get() {
    if (m_readPos == m_fullness) {
      xReadIn();
    }
    return m_buffer[m_readPos++];
  }

  std::size_t bytesRead() const { return m_bytesRead + m_readPos; }

private:
  void xReadIn() {
    if (!m_is) {
      ERROR("Input stream pointer is null.");
    }
    m_is->read(reinterpret_cast<char *>(m_buffer), m_bufferSize);
    m_fullness = m_is->gcount();
    if (!m_fullness) {
      ERROR("No further data available in input stream.");
    } else if (m_is->eof()) {
      m_is->clear(m_is->rdstate() & (std::istream::badbit | std::istream::goodbit));
    }
    if (!(*m_is) || !m_is->good()) {
      ERROR("Error while reading data.");
    }
    m_bytesRead += m_readPos;
    m_readPos = 0;
  }

  void xRewind() {
    if (m_readPos < m_fullness) {
      m_is->seekg(std::istream::off_type(m_readPos) - std::istream::off_type(m_fullness), std::istream::cur);
      if (!(*m_is) || !m_is->good()) {
        ERROR("Could not rewind input stream.");
      }
    }
  }

private:
  std::istream *m_is;
  const size_t m_bufferSize;
  size_t m_fullness;
  size_t m_readPos;
  size_t m_bytesRead;
  uint8_t *m_buffer;
};
