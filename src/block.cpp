
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <iostream>

#include "block.h"


Block::Block() : m_size(), m_memory(nullptr), m_data(nullptr), m_stride(0) {}


Block::Block(const Size &_s) : m_size(_s), m_memory(new int32_t[m_size.numSamples()]), m_data(m_memory), m_stride(m_size.w) {}


Block::Block(const Size &_s, int32_t *_mem) : m_size(_s), m_memory(nullptr), m_data(_mem), m_stride(m_size.w) {}


Block::Block(const Block &_b) : m_size(_b.m_size), m_memory(new int32_t[m_size.numSamples()]), m_data(m_memory), m_stride(m_size.w) { *this = _b; }


Block::Block(Block &&_b) noexcept : m_size(_b.m_size), m_memory(_b.m_memory), m_data(_b.m_data), m_stride(_b.m_stride) { _b.m_memory = nullptr; }


Block::~Block() { delete[] m_memory; }


Block &Block::recreate(const Size &_s, const bool _forceNewMemory) {
  if (m_size.numSamples() && !m_memory) {
    ERROR("Cannot be called for a block view.");
  }
  if (_s <= m_size && !_forceNewMemory) {
    m_size = _s;
    return *this;
  }
  delete[] m_memory;
  m_size = _s;
  m_memory = new int32_t[m_size.numSamples()];
  m_data = m_memory;
  m_stride = m_size.w;
  return *this;
}


Block &Block::fromImage(const Image &_img, const int _bd) {
  if (!_img.valid()) {
    ERROR("Invalid image.");
  }
  if (m_size != _img.size()) {
    ERROR("Cannot assign a " << _img.size() << " image to a " << m_size << " block.");
  }
  const int lshift = _bd - _img.bitDepth();
  const size_t stride = _img.stride();
  int32_t *des = m_data;
  if (_img.bitDepth() > 8) {
    const uint16_t *src = _img.data16();
    if (lshift < 0) {
      const int rshift = -lshift;
      const int add = (1 << rshift) >> 1;
      for (int y = 0; y < m_size.h; y++, des += m_stride, src += stride)
        for (int x = 0; x < m_size.w; x++)
          des[x] = (int32_t(src[x]) + add) >> rshift;
    } else {
      for (int y = 0; y < m_size.h; y++, des += m_stride, src += stride)
        for (int x = 0; x < m_size.w; x++)
          des[x] = int32_t(src[x]) << lshift;
    }
  } else {
    const uint8_t *src = _img.data8();
    if (lshift < 0) {
      const int rshift = -lshift;
      const int add = (1 << rshift) >> 1;
      for (int y = 0; y < m_size.h; y++, des += m_stride, src += stride)
        for (int x = 0; x < m_size.w; x++)
          des[x] = (int32_t(src[x]) + add) >> rshift;
    } else {
      for (int y = 0; y < m_size.h; y++, des += m_stride, src += stride)
        for (int x = 0; x < m_size.w; x++)
          des[x] = int32_t(src[x]) << lshift;
    }
  }
  return *this;
}

Block &Block::correlationBlock(const double correlation,const int scalingFactor) {
  int height = m_size.h;
  int width = m_size.w;
  int max_diff = std::max(height, width);

  // Initializes pow_cache
  double pow_cache[64]; // Maximum of 64x64 Blocksize
  if (max_diff > 64) {
    ERROR("Carefull, correlation calculation only supports up to Blocksize of 64x64")
  }
  // 1. Precompute powers of correlation: correlation^d for d = 0, 1, ..., max_diff
  for (int d = 0; d < max_diff; ++d) {
    pow_cache[d] = std::pow(correlation, d);
  }

  // 2. Fill the block using the cache
  int32_t *src = m_data;
  for (int y = 0; y < height; y++, src += m_stride) {
    for (int x = 0; x < width; x++) {
      int diff = std::abs(y - x);
      double val = pow_cache[diff];
      src[x] = static_cast<int>(std::round(val * scalingFactor));
    }
  }
  return *this;
}

Image Block::toImage(const int _bd, const ImgFormat &_fmt) const {
  if (!valid()) {
    ERROR("Invalid block.");
  }
  Image image(ImgFormat(_fmt.type, _fmt.bitDepth, m_size));
  const int32_t *src = m_data;
  const size_t stride = image.stride();
  const int lshift = image.bitDepth() - _bd;
  const int maxVal = (1 << image.bitDepth()) - 1;
  if (image.bitDepth() > 8) {
    uint16_t *des = image.data16();
    if (lshift >= 0) {
      for (int y = 0; y < m_size.h; y++, src += m_stride, des += stride)
        for (int x = 0; x < m_size.w; x++)
          des[x] = (uint16_t) std::max<int32_t>(0, std::min<int32_t>(maxVal, src[x] << lshift));
    } else {
      const int rshift = -lshift;
      const int add = (1 << rshift) >> 1;
      for (int y = 0; y < m_size.h; y++, src += m_stride, des += stride)
        for (int x = 0; x < m_size.w; x++)
          des[x] = (uint16_t) std::max<int32_t>(0, std::min<int32_t>(maxVal, (src[x] + add) >> rshift));
    }
  } else {
    uint8_t *des = image.data8();
    if (lshift >= 0) {
      for (int y = 0; y < m_size.h; y++, src += m_stride, des += stride)
        for (int x = 0; x < m_size.w; x++)
          des[x] = (uint8_t) std::max<int32_t>(0, std::min<int32_t>(maxVal, src[x] << lshift));
    } else {
      const int rshift = -lshift;
      const int add = (1 << rshift) >> 1;
      for (int y = 0; y < m_size.h; y++, src += m_stride, des += stride)
        for (int x = 0; x < m_size.w; x++)
          des[x] = (uint8_t) std::max<int32_t>(0, std::min<int32_t>(maxVal, (src[x] + add) >> rshift));
    }
  }
  return image;
}


const Block Block::operator()(const Pos &_p, const Size &_s) const {
  if (_p + _s > m_size) {
    ERROR("Cannot access subblock of " << _s << " samples at position " << _p << " of a " << m_size << " block.");
  }
  Block blk;
  blk.m_size = _s;
  blk.m_stride = m_stride;
  blk.m_data = m_data + _p.offset(m_stride);
  return blk;
}


Block Block::operator()(const Pos &_p, const Size &_s) {
  if (_p + _s > m_size) {
    ERROR("Cannot access subblock of " << _s << " samples at position " << _p << " of a " << m_size << " block.");
  }
  Block blk;
  blk.m_size = _s;
  blk.m_stride = m_stride;
  blk.m_data = m_data + _p.offset(m_stride);
  return blk;
}


const Block Block::operator()(const Pos &_p) const {
  if (_p >= m_size) {
    ERROR("Cannot access subblock of at position " << _p << " of a " << m_size << " block.");
  }
  Block blk;
  blk.m_size = m_size - _p;
  blk.m_stride = m_stride;
  blk.m_data = m_data + _p.offset(m_stride);
  return blk;
}


Block Block::operator()(const Pos &_p) {
  if (_p >= m_size) {
    ERROR("Cannot access subblock of at position " << _p << " of a " << m_size << " block.");
  }
  Block blk;
  blk.m_size = m_size - _p;
  blk.m_stride = m_stride;
  blk.m_data = m_data + _p.offset(m_stride);
  return blk;
}


const Block Block::operator()(const Size &_s) const {
  if (_s > m_size) {
    ERROR("Cannot access subblock of " << _s << " samples at start of a " << m_size << " block.");
  }
  Block blk;
  blk.m_size = _s;
  blk.m_stride = m_stride;
  blk.m_data = m_data;
  return blk;
}


Block Block::operator()(const Size &_s) {
  if (_s > m_size) {
    ERROR("Cannot access subblock of " << _s << " samples at start of a " << m_size << " block.");
  }
  Block blk;
  blk.m_size = _s;
  blk.m_stride = m_stride;
  blk.m_data = m_data;
  return blk;
}


Block &Block::operator=(const Block &_b) {
  if (m_size != _b.m_size) {
    ERROR("Cannot assign a " << _b.m_size << " block to a " << m_size << " block.");
  }
  if (this == &_b) {
    return *this;
  }
  if (size_t(m_size.w) == m_stride && size_t(_b.m_size.w) == _b.m_stride) {
    ::memcpy(m_data, _b.m_data, m_size.numSamples() * sizeof(int32_t));
  } else {
    const int32_t *src = _b.m_data;
    int32_t *des = m_data;
    for (int y = 0; y < m_size.h; y++, src += _b.m_stride, des += m_stride)
      ::memcpy(des, src, int64_t(m_size.w) * sizeof(int32_t));
  }
  return *this;
}


Block &Block::operator=(const int _v) {
  int32_t *des = m_data;
  for (int y = 0; y < m_size.h; y++, des += m_stride)
    for (int x = 0; x < m_size.w; x++)
      des[x] = _v;
  return *this;
}


Block &Block::pad(const Size &_s, const Pos &_tl) {
  const Pos end = _tl + _s;
  if (!(_tl >= Pos() && _s > Size() && _tl + _s <= m_size)) {
    ERROR("Invalid range specification.");
  }
  int32_t *dat = m_data + _tl.offset(m_stride);
  for (int y = _tl.y; y < end.y; y++, dat += m_stride) {
    //--- left ---
    const int32_t l = dat[_tl.x];
    for (int x = 0; x < _tl.x; x++)
      dat[x] = l;
    //--- right ---
    const int32_t r = dat[end.x - 1];
    for (int x = end.x; x < m_size.w; x++)
      dat[x] = r;
  }
  //--- top ---
  dat = m_data;
  const int32_t *first = m_data + m_stride * size_t(_tl.y);
  for (int y = 0; y < _tl.y; y++, dat += m_stride)
    ::memcpy(dat, first, m_size.w * sizeof(int32_t));
  //--- bottom ---
  dat = m_data + m_stride * size_t(end.y);
  const int32_t *last = dat - m_stride;
  for (int y = end.y; y < m_size.h; y++, dat += m_stride)
    ::memcpy(dat, last, m_size.w * sizeof(int32_t));
  return *this;
}


Block &Block::bdClip(const int _bd) {
  const int32_t maxVal = (1 << _bd) - 1;
  int32_t *dat = m_data;
  for (int y = 0; y < m_size.h; y++, dat += m_stride)
    for (int x = 0; x < m_size.w; x++)
      dat[x] = std::max<int32_t>(0, std::min<int32_t>(maxVal, dat[x]));
  return *this;
}


Block &Block::operator+=(const Block &_b) {
  if (m_size != _b.m_size) {
    ERROR("Cannot add a " << _b.m_size << " block to a " << m_size << " block.");
  }
  const int32_t *src = _b.m_data;
  int32_t *des = m_data;
  for (int y = 0; y < m_size.h; y++, src += _b.m_stride, des += m_stride)
    for (int x = 0; x < m_size.w; x++)
      des[x] += src[x];
  return *this;
}


Block &Block::operator-=(const Block &_b) {
  if (m_size != _b.m_size) {
    ERROR("Cannot subtract a " << _b.m_size << " block from a " << m_size << " block.");
  }
  const int32_t *src = _b.m_data;
  int32_t *des = m_data;
  for (int y = 0; y < m_size.h; y++, src += _b.m_stride, des += m_stride)
    for (int x = 0; x < m_size.w; x++)
      des[x] -= src[x];
  return *this;
}


int64_t Block::calcSSD(const Block &_b) const {
  if (m_size != _b.m_size) {
    ERROR("Cannot calculated SSD between a " << _b.m_size << " block and a " << m_size << " block.");
  }
  const int32_t *srcA = _b.m_data;
  const int32_t *srcB = m_data;
  int64_t ssd = 0;
  for (int y = 0; y < m_size.h; y++, srcA += _b.m_stride, srcB += m_stride)
    for (int x = 0; x < m_size.w; x++) {
      int64_t d = srcA[x] - srcB[x];
      ssd += d * d;
    }
  return ssd;
}

int64_t Block::calcSAD(const Block &_b) const {
  if (m_size != _b.m_size) {
    ERROR("Cannot calculated SAD between a " << _b.m_size << " block and a " << m_size << " block.");
  }
  const int32_t *srcA = _b.m_data;
  const int32_t *srcB = m_data;
  int64_t sad = 0;
  for (int y = 0; y < m_size.h; y++, srcA += _b.m_stride, srcB += m_stride)
    for (int x = 0; x < m_size.w; x++) {
      sad += std::abs(srcA[x] - srcB[x]);
    }
  return sad;
}

int64_t Block::calcMAD() const {
  const int32_t *src = m_data;
  const int64_t numSamples = m_size.w * m_size.h;
  int64_t mad = 0;
  // 1. calculate mean
  for (int y = 0; y < m_size.h; y++, src += m_stride)
    for (int x = 0; x < m_size.w; x++) {
      mad += std::abs(src[x]);
    }
  mad /= numSamples;
  return mad;
}

double Block::calcSPV(const int ScalingFactor) const {
  double spv = 0;
  double scaleSq = static_cast<double>(ScalingFactor) * ScalingFactor;

  const int32_t *src_u = m_data;
  for (int i = 0; i < m_size.h; i ++, src_u += m_stride) {
    const int32_t *src_v = m_data;
    for (int j = 0; j < m_size.w; j++, src_v += m_stride) {
      int64_t val_u = src_u[i];
      int64_t val_v = src_v[j];
      spv += (val_u * val_v) / scaleSq;
    }
  }
  return spv;
}

// THIS FUNCTION is preferred to be used
int64_t Block::calcModifiedSAD(const Block &_b, const float (&weights)[64]) const {
  if (m_size != _b.m_size) {
    ERROR("Cannot calculated SAD between a " << _b.m_size << " block and a " << m_size << " block.");
  }
  const int32_t *srcA = _b.m_data;
  const int32_t *srcB = m_data;
  int64_t modifiedSAD = 0;
  for (int y = 0; y < m_size.h; y++, srcA += _b.m_stride, srcB += m_stride) {
    for (int x = 0; x < m_size.w; x++) {
      // Weight represented as Q16 fixed point.
      const int64_t w = static_cast<int64_t>(std::round(weights[x + y * m_stride] * 65536.0f));

      const int64_t a = static_cast<int64_t>(srcA[x]) << 16;

      const int64_t b = static_cast<int64_t>(srcB[x]) * w;

      modifiedSAD += std::abs(a - b);
    }
  }
  return (modifiedSAD + 32768) >> 16;
}


Block Block::adjustBlock(const float (&weights)[64]) const {
  if (m_size != Size(8, 8)) {
    ERROR("Cannot adjust block sizes from " << m_size << " block.");
  }
  // Access Point of old block
  const int32_t *srcA = m_data;
  // creating memory for new Block
  int32_t *mem = new int32_t[m_size.w * m_size.h];
  memset(mem, 0, m_size.w * m_size.h * sizeof(int32_t));

  // adjustment
  for (int y = 0; y < m_size.h; y++, srcA += m_stride)
    for (int x = 0; x < m_size.w; x++) {
      mem[x + y * m_stride] = srcA[x] * (weights[m_stride * x + y] * float(1 << 16));
    }
  // creating Block object
  Block newBlock = Block(m_size, mem);
  return newBlock;
}

void Block::changeCoefficent(const int32_t value, Pos position) const {
    m_data[position.x + position.y * m_stride] = value;
}


void Block::print() const {
  std::cout << "Block " << m_size.w << "x" << m_size.h << "\n";

  for (int y = 0; y < m_size.h; ++y) {
    for (int x = 0; x < m_size.w; ++x) {
      std::cout << std::setw(6) << m_data[y * m_stride + x];
    }
    std::cout << '\n';
  }
}