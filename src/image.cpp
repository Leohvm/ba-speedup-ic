
#include <cmath>
#include <cstring>
#include <limits>
#include <string>

#include "image.h"


ImgFormat::ImgFormat(const int _bd) : type(ImgType::PGM), size(), bitDepth(_bd) {}

ImgFormat::ImgFormat(const ImgType _type, const int _bd, const Size _size) : type(_type), size(_size), bitDepth(_bd) {}

size_t ImgFormat::lumaSize() const { return size.numSamples(); }

size_t ImgFormat::chromaSize() const {
  size_t csize = 0;
  switch (type) {
    case ImgType::YUV444:
      csize = lumaSize() << 1;
      break;
    case ImgType::YUV422:
      csize = lumaSize();
      break;
    case ImgType::YUV420:
      csize = lumaSize() >> 1;
      break;
    default:
      break;
  }
  return csize;
}

size_t ImgFormat::memorySize() const {
  size_t msize = 0;
  switch (type) {
    case ImgType::YUV444:
      msize = lumaSize() * 3;
      break;
    case ImgType::YUV422:
      msize = lumaSize() * 2;
      break;
    case ImgType::YUV420:
      msize = lumaSize() * 3 / 2;
      break;
    default:
      msize = lumaSize();
      break;
  }
  return msize;
}

size_t ImgFormat::memorySize8() const {
  if (bitDepth > 8)
    return memorySize() << 1;
  return memorySize();
}

size_t ImgFormat::memorySize16() const {
  if (bitDepth > 8)
    return memorySize();
  return (memorySize() + 1) >> 1;
}


Image::Image(const ImgFormat &_fmt) : m_format(_fmt), m_data(nullptr) { xCreate(true); }

Image::Image(Image &&_img) noexcept : Image(ImgFormat()) { *this = std::move(_img); }

Image::Image(const Image &_img) : Image(ImgFormat()) { *this = _img; }

Image::~Image() { delete[] m_data; }

Image &Image::operator=(Image &&_img) noexcept {
  delete[] m_data;
  m_format = _img.m_format;
  m_data = _img.m_data;
  _img.m_data = nullptr;
  return *this;
}

Image &Image::operator=(const Image &_img) {
  delete[] m_data;
  m_format = _img.m_format;
  xCreate(false);
  ::memcpy(m_data, _img.m_data, m_format.memorySize8());
  return *this;
}

bool Image::read(std::istream &_is, const int _num) {
  for (int k = 0; k < _num; k++)
    if (!xRead(_is))
      return false;
  return true;
}

void Image::write(std::ostream &_os) const {
  if (m_format.type == ImgType::PGM)
    return xWritePGM(_os);
  return xWriteRaw(_os);
}

double Image::psnr(const Image &_img) const {
  if (m_format.size != _img.m_format.size || !valid()) {
    ERROR("Cannot calculate PSNR between images of sizes " << m_format.size << " and " << _img.m_format.size << ".");
  }
  int64_t sum = 0;
  const int64_t num = m_format.size.numSamples();
  const int bd = std::max(m_format.bitDepth, _img.m_format.bitDepth);
  const int lsc = bd - m_format.bitDepth;
  const int lsr = bd - _img.m_format.bitDepth;
  if (m_format.bitDepth > 8) {
    if (_img.m_format.bitDepth > 8) {
      const uint16_t *cur = data16();
      const uint16_t *ref = _img.data16();
      for (int k = 0; k < num; k++) {
        int64_t diff = (int64_t(cur[k]) << lsc) - (int64_t(ref[k]) << lsr);
        sum += diff * diff;
      }
    } else {
      const uint16_t *cur = data16();
      const uint8_t *ref = _img.data8();
      for (int k = 0; k < num; k++) {
        int64_t diff = (int64_t(cur[k]) << lsc) - (int64_t(ref[k]) << lsr);
        sum += diff * diff;
      }
    }
  } else {
    if (_img.m_format.bitDepth > 8) {
      const uint8_t *cur = data8();
      const uint16_t *ref = _img.data16();
      for (int k = 0; k < num; k++) {
        int64_t diff = (int64_t(cur[k]) << lsc) - (int64_t(ref[k]) << lsr);
        sum += diff * diff;
      }
    } else {
      const uint8_t *cur = data8();
      const uint8_t *ref = _img.data8();
      for (int k = 0; k < num; k++) {
        int64_t diff = (int64_t(cur[k]) << lsc) - (int64_t(ref[k]) << lsr);
        sum += diff * diff;
      }
    }
  }
  if (sum) {
    const double maxVal = double(bd >= 8 ? 255 << (bd - 8) : (256 >> (8 - bd)) - 1);
    return 10.0 * log10(maxVal * maxVal * (double) num / (double) sum);
  }
  return std::numeric_limits<double>::infinity();
}

void Image::xCreate(bool _fillChroma) {
  const size_t ui16Size = m_format.memorySize16();
  if (ui16Size) {
    if (m_format.bitDepth < 1 || m_format.bitDepth > 16) {
      ERROR("Invalid bit depth (" << m_format.bitDepth << ").");
    }
    m_data = new uint16_t[ui16Size];
    if (_fillChroma) {
      const size_t csize = m_format.chromaSize();
      if (csize) {
        if (m_format.bitDepth > 8) {
          uint16_t *cdat = m_data + m_format.lumaSize();
          uint16_t cval = uint16_t((1 << m_format.bitDepth) >> 1);
          for (size_t k = 0; k < csize; k++)
            cdat[k] = cval;
        } else {
          uint8_t *cdat = reinterpret_cast<uint8_t *>(m_data) + m_format.lumaSize();
          uint8_t cval = uint8_t((1 << m_format.bitDepth) >> 1);
          for (size_t k = 0; k < csize; k++)
            cdat[k] = cval;
        }
      }
    }
  }
}

bool Image::xRead(std::istream &_is) {
  if (m_format.type == ImgType::PGM)
    return xReadPGM(_is);
  return xReadRaw(_is);
}

bool Image::xReadPGM(std::istream &_is) {
  if (!_is || !_is.good()) {
    ERROR("Invalid input stream.");
  }
  std::string pgm_header = "P5", header;
  int width = 0, height = 0, maxVal = 0;
  char single_whitespace = 'x';
  char header_str[3] = "xx";
  _is.read(header_str, 2);
  header = std::string(header_str);
  if (!_is || !_is.good()) {
    return false;
  }
  if (header != pgm_header) {
    ERROR("Incorrect magic number (\"" << header << "\" instead of \"" << pgm_header << "\").");
  }
  _is >> width >> height >> maxVal;
  _is.read(&single_whitespace, 1);
  if (!_is || !_is.good()) {
    ERROR("Stream ended before reading PGM header completed.");
  }
  if (width <= 0 || width > (1 << 16) || height <= 0 || height > (1 << 16)) {
    ERROR("PGM has invalid dimensions (" << Size(width, height) << ").");
  }
  if (maxVal <= 0 || maxVal >= (1 << 16)) {
    ERROR("PGM has invalid bit depth (maxVal = " << maxVal << ").");
  }
  if (single_whitespace != ' ' && single_whitespace != '\t' && single_whitespace != '\n') {
    ERROR("PGM has invalid last header character.");
  }
  Image image(ImgFormat(ImgType::PGM, floor_log2(maxVal) + 1, Size(width, height)));
  _is.read(reinterpret_cast<char *>(image.m_data), image.m_format.memorySize8());
  if (!_is || !_is.good()) {
    ERROR("Stream ended before reading PGM image data completed.");
  }
  if (image.m_format.bitDepth > 8) {
    const size_t numBytes = image.m_format.memorySize8();
    char *data = reinterpret_cast<char *>(image.m_data);
    for (size_t k = 0; k < numBytes; k += 2)
      std::swap(data[k], data[k + 1]);
  }
  *this = std::move(image);
  return true;
}

bool Image::xReadRaw(std::istream &_is) {
  if (!valid()) {
    ERROR("Trying to read data into invalid raw image.");
  }
  if (!_is || !_is.good()) {
    ERROR("Invalid input stream.");
  }
  _is.read(reinterpret_cast<char *>(m_data), m_format.memorySize8());
  if (!_is || !_is.good()) {
    return false;
  }
  return true;
}

void Image::xWritePGM(std::ostream &_os) const {
  if (!valid()) {
    ERROR("Trying to write invalid PGM image.");
  }
  if (!_os || !_os.good()) {
    ERROR("Invalid output stream.");
  }
  _os << "P5" << std::endl;
  _os << m_format.size.w << ' ' << m_format.size.h << std::endl;
  _os << (1 << m_format.bitDepth) - 1 << std::endl;
  if (m_format.bitDepth <= 8) {
    _os.write(reinterpret_cast<const char *>(m_data), m_format.memorySize8());
  } else {
    size_t numBytes = m_format.memorySize8();
    char *roData = new char[numBytes];
    ::memcpy(roData, m_data, numBytes);
    for (size_t k = 0; k < numBytes; k += 2)
      std::swap(roData[k], roData[k + 1]);
    _os.write(roData, m_format.memorySize8());
    delete[] roData;
  }
  if (!_os || !_os.good()) {
    ERROR("Could not completely write pgm image to stream.");
  }
}

void Image::xWriteRaw(std::ostream &_os) const {
  if (!valid()) {
    ERROR("Trying to write invalid raw image.");
  }
  if (!_os || !_os.good()) {
    ERROR("Invalid output stream.");
  }
  _os.write(reinterpret_cast<const char *>(m_data), m_format.memorySize8());
  if (!_os || !_os.good()) {
    ERROR("Could not completely write raw image to stream.");
  }
}
