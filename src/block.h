
#pragma once

#include "image.h"


class Block {
public:
  Block();
  Block(const Size &_s);
  Block(const Size &_s, int32_t *_mem); // be careful (mem is directly used)
  Block(const Block &_b);
  Block(Block &&_b) noexcept;
  ~Block();

  Block &recreate(const Size &_s, const bool _forceNewMemory = false);
  Block &fromImage(const Image &_img, const int _bd);
  Block &correlationBlock(const double correlation, const int scalingFactor);
  Image toImage(const int _bd, const ImgFormat &_fmt) const;

  const Block operator()(const Pos &_p, const Size &_s) const;
  Block operator()(const Pos &_p, const Size &_s);
  const Block operator()(const Pos &_p) const;
  Block operator()(const Pos &_p);
  const Block operator()(const Size &_s) const;
  Block operator()(const Size &_s);

  Block &operator=(const Block &_b);
  Block &operator=(const int _v);
  Block &pad(const Size &_in, const Pos &_tl = Pos());
  Block &bdClip(const int _bd);
  Block &operator+=(const Block &_b);
  Block &operator-=(const Block &_b);

public:
  bool valid() const { return m_size.numSamples(); }
  const Size &size() const { return m_size; }
  Size &size() { return m_size; }
  const int32_t *data() const { return m_data; }
  int32_t *data() { return m_data; }
  const int32_t *data(const Pos &_p) const { return m_data + _p.offset(m_stride); }
  int32_t *data(const Pos &_p) { return m_data + _p.offset(m_stride); }
  const int32_t *operator[](const int _y) const { return m_data + _y * m_stride; }
  int32_t *operator[](const int _y) { return m_data + _y * m_stride; }
  size_t stride() const { return m_stride; }

public:
  int64_t calcSSD(const Block &_b) const;
  int64_t calcSAD(const Block &_b) const;
  int64_t calcMAD()                const;
  double  calcSPV(const int ScalingFactor) const;
  int64_t calcModifiedSAD(const Block &_b, const float (&weights)[64]) const;
  Block adjustBlock(const float (&weights)[64]) const;
  void changeCoefficent(const int32_t value, Pos position) const;
  void print() const;

private:
  Size m_size;
  int32_t *m_memory;
  int32_t *m_data;
  size_t m_stride;
};
