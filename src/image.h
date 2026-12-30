#pragma once

#include <iostream>

#include "posSize.h"


enum class ImgType {
  PGM,
  YUV400,
  YUV420,
  YUV422,
  YUV444,
};


struct ImgFormat {
  ImgType type;
  Size size;
  int bitDepth;

  ImgFormat(const int _bd = 0);
  ImgFormat(const ImgType _type, const int _bd, const Size _size = Size());
  size_t lumaSize() const;
  size_t chromaSize() const;
  size_t memorySize() const;
  size_t memorySize8() const;
  size_t memorySize16() const;
};


class Image {
public:
  Image(const ImgFormat &_fmt);
  Image(Image &&_img) noexcept;
  Image(const Image &_img);
  ~Image();

  Image &operator=(Image &&_img) noexcept;
  Image &operator=(const Image &_img);
  bool read(std::istream &_is, const int _num = 1);
  void write(std::ostream &_os) const;
  double psnr(const Image &_img) const;

  bool valid() const { return m_format.size.numSamples(); }
  const Size &size() const { return m_format.size; }
  size_t stride() const { return m_format.size.w; }
  int bitDepth() const { return m_format.bitDepth; }
  const uint16_t *data16() const { return m_format.bitDepth > 8 ? m_data : nullptr; }
  const uint8_t *data8() const { return m_format.bitDepth > 8 ? nullptr : reinterpret_cast<const uint8_t *>(m_data); }
  uint16_t *data16() { return m_format.bitDepth > 8 ? m_data : nullptr; }
  uint8_t *data8() { return m_format.bitDepth > 8 ? nullptr : reinterpret_cast<uint8_t *>(m_data); }

private:
  void xCreate(const bool _fillChroma);
  bool xRead(std::istream &_is);
  bool xReadPGM(std::istream &_is);
  bool xReadRaw(std::istream &_is);
  void xWritePGM(std::ostream &_os) const;
  void xWriteRaw(std::ostream &_os) const;

private:
  ImgFormat m_format;
  uint16_t *m_data;
};
