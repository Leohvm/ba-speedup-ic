
#include <bit>
#include <cmath>
#include <cstring>

#include "encoder.h"
#include "entropyCoding.h"
#include "transform.h"


Transform::Transform() {}


void Transform::initPicture(const PicHeader &_ph, const EncControl *_encCtrl) {
  m_bd = _ph.bitDepth();
  m_tcBD = _ph.trCoeffBitDepth();
  m_tcBDEnc = (_encCtrl && _encCtrl->trCoeffBitDepthEnc ? _encCtrl->trCoeffBitDepthEnc : m_tcBD);
}


void Transform::uninit() {
  m_bd = 0;
  m_tcBD = 0;
  m_tcBDEnc = 0;
}


const int horType[6] = {DCT2, DST7, DST7, DCT8, DCT8, HADA};
const int verType[6] = {DCT2, DST7, DCT8, DST7, DCT8, HADA};


Block Transform::transform(const Block &_inBlk, const int _tid) const {
  int tmp[64 * 64];
  Block tcoeff(_inBlk.size());
  const int w = _inBlk.size().w;
  const int h = _inBlk.size().h;
  const int shift1st = ((floor_log2(w)) + m_bd + 6) - (m_tcBDEnc - 1);
  const int shift2nd = (floor_log2(h)) + 6;
  fwdCoreTransform(w, horType[_tid], _inBlk.data(), tmp, shift1st, h);
  fwdCoreTransform(h, verType[_tid], tmp, tcoeff.data(), shift2nd, w);
  return tcoeff;
}


Block Transform::invTransform(const Block &_inBlk, const int _tid) const {
  int tmp[64 * 64];
  Block recRes(_inBlk.size());
  const int w = _inBlk.size().w;
  const int h = _inBlk.size().h;
  const int shift1st = 6 + 1; // 1 has been added to shift_1st at the expense of shift_2nd
  const int shift2nd = (6 + (m_tcBD - 1) - 1) - m_bd;
  const int clipMin = -(1 << (m_tcBD - 1));
  const int clipMax = (1 << (m_tcBD - 1)) - 1;
  const int pelMin = -(1 << (16 - 1));
  const int pelMax = (1 << (16 - 1)) - 1;
  invCoreTransform(h, verType[_tid], _inBlk.data(), tmp, shift1st, w, clipMin, clipMax);
  invCoreTransform(w, horType[_tid], tmp, recRes.data(), shift2nd, h, pelMin, pelMax);
  return recRes;
}


template<int uiTrSize>
inline void forwardMatrixMult(const int *src, int *dst, int shift, int line, const int *tc) {
  const int rnd_factor = (1 << shift) >> 1;
  const int reducedLine = line;
  const int cutoff = uiTrSize;
  int *pCoef;

  for (int i = 0; i < reducedLine; i++) {
    pCoef = dst;
    const int *iT = tc;
    for (int j = 0; j < cutoff; j++) {
      int iSum = 0;
      for (int k = 0; k < uiTrSize; k++) {
        iSum += src[k] * iT[k];
      }
      pCoef[i] = (iSum + rnd_factor) >> shift;
      pCoef += line;
      iT += uiTrSize;
    }
    src += uiTrSize;
  }
}


template<int uiTrSize>
inline void inverseMatrixMult(const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum, const int *iT) {
  const int rnd_factor = 1 << (shift - 1);
  const int reducedLine = line;
  const int cutoff = uiTrSize;

  memset(dst, 0, reducedLine * uiTrSize * sizeof(int));

  for (int k = 0; k < cutoff; k++) {
    const int *srcPtr = &src[k * line];
    for (int i = 0; i < reducedLine; i++) {
      int *dstPtr = &dst[i * uiTrSize];
      const int *itPtr = &iT[k * uiTrSize];
      for (int j = 0; j < uiTrSize; j++) {
        *dstPtr++ += *srcPtr * *itPtr++;
      }
      srcPtr++;
    }
  }

  for (int i = 0; i < reducedLine; i++) {
    int *dstPtr = &dst[i * uiTrSize];
    for (int j = 0; j < uiTrSize; j++, dstPtr++) {
      *dstPtr = Clip3(outputMinimum, outputMaximum, (*dstPtr + rnd_factor) >> shift);
    }
  }
}


Block Transform::hada_transform(const Block &_inBlk) const {
  int tmp[64 * 64];
  Block out(_inBlk.size());
  const int w = _inBlk.size().w;
  const int h = _inBlk.size().h;
  fwdCoreTransform(w, HADA, _inBlk.data(), tmp, 0, h);
  fwdCoreTransform(h, HADA, tmp, out.data(), log2(h), w);
  return out;
}

Block Transform::dct2_transform(const Block &_inBlk) const {
  int tmp[64 * 64];
  Block out(_inBlk.size());
  const int w = _inBlk.size().w;
  const int h = _inBlk.size().h;
  fwdCoreTransform(w, DCT2, _inBlk.data(), tmp, 0, h);
  fwdCoreTransform(h, DCT2, tmp, out.data(), 12+log2(h*sqrt(w)), w);
  return out;
}

namespace {
  // In-place 1D Walsh-Hadamard transform.
  // `n` must be a power of two.
  inline void fwht1d(int *v, const int n) {
    for (int len = 1; len < n; len <<= 1) {
      const int step = len << 1;
      for (int i = 0; i < n; i += step) {
        for (int j = 0; j < len; ++j) {
          const int a = v[i + j];
          const int b = v[i + j + len];
          v[i + j] = a + b;
          v[i + j + len] = a - b;
        }
      }
    }
  }

  inline int sequencyToNaturalIndex(const int sequency, const int n) {
    const int gray = sequency ^ (sequency >> 1);
    int natural = 0;
    for (int i = 0; i < log2(n); ++i) {
      natural = (natural << 1) | ((gray >> i) & 1);
    }
    return natural;
  }
} // namespace

Block Transform::fast_hada_transform(const Block &_inBlk) const {
  int tmp[64 * 64];
  int column[64];
  Block out(_inBlk.size());
  const int width = _inBlk.size().w;
  const int height = _inBlk.size().h;

  // The final normalisation matches the reference Hadamard implementation.
  const int normalisationShift = log2(height);
  const int roundingOffset = (1 << normalisationShift) >> 1;

  // First pass: transform each row in-place into the temporary buffer.
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      tmp[y * width + x] = _inBlk[y][x];
    }
    fwht1d(&tmp[y * width], width);
  }

  // Second pass: collect one column at a time, transform it, and store the result.
  for (int x = 0; x < width; ++x) {
    for (int y = 0; y < height; ++y) {
      column[y] = tmp[y * width + x];
    }

    fwht1d(column, height);

    for (int y = 0; y < height; ++y) {
      out[y][x] = (column[y] + roundingOffset) >> normalisationShift;
    }
  }

  return out;
}

Block Transform::fast_hada_sequency_transform(const Block &_inBlk) const {
  int tmp[64 * 64];
  int column[64];
  Block out(_inBlk.size());
  const int width = _inBlk.size().w;
  const int height = _inBlk.size().h;

  const int normalisationShift = log2(height);
  const int roundingOffset = (1 << normalisationShift) >> 1;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      tmp[y * width + x] = _inBlk[y][x];
    }
    fwht1d(&tmp[y * width], width);
  }

  for (int sequencyX = 0; sequencyX < width; ++sequencyX) {
    const int naturalX = sequencyToNaturalIndex(sequencyX, width);
    for (int y = 0; y < height; ++y) {
      column[y] = tmp[y * width + naturalX];
    }

    fwht1d(column, height);

    for (int sequencyY = 0; sequencyY < height; ++sequencyY) {
      const int naturalY = sequencyToNaturalIndex(sequencyY, height);
      out[sequencyY][sequencyX] = (column[naturalY] + roundingOffset) >> normalisationShift;
    }
  }

  return out;
}


void fwdCoreTransform(int size, const int trType, const int *src, int *dst, int shift, int line) {
  if (size == 4)
    fastForwardTr_B4(trType, src, dst, shift, line);
  else if (size == 8)
    fastForwardTr_B8(trType, src, dst, shift, line);
  else if (size == 16)
    fastForwardTr_B16(trType, src, dst, shift, line);
  else if (size == 32)
    fastForwardTr_B32(trType, src, dst, shift, line);
  else
    fastForwardTr_B64(trType, src, dst, shift, line);
}

void invCoreTransform(int size, const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum) {
  if (size == 4)
    fastInverseTr_B4(trType, src, dst, shift, line, outputMinimum, outputMaximum);
  else if (size == 8)
    fastInverseTr_B8(trType, src, dst, shift, line, outputMinimum, outputMaximum);
  else if (size == 16)
    fastInverseTr_B16(trType, src, dst, shift, line, outputMinimum, outputMaximum);
  else if (size == 32)
    fastInverseTr_B32(trType, src, dst, shift, line, outputMinimum, outputMaximum);
  else
    fastInverseTr_B64(trType, src, dst, shift, line, outputMinimum, outputMaximum);
}


void fastForwardTr_B4(const int trType, const int *src, int *dst, int shift, int line) { forwardMatrixMult<4>(src, dst, shift, line, g_aiTr4[trType][0]); }
void fastInverseTr_B4(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum) {
  inverseMatrixMult<4>(src, dst, shift, line, outputMinimum, outputMaximum, g_aiTr4[trType][0]);
}
void fastForwardTr_B8(const int trType, const int *src, int *dst, int shift, int line) { forwardMatrixMult<8>(src, dst, shift, line, g_aiTr8[trType][0]); }
void fastInverseTr_B8(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum) {
  inverseMatrixMult<8>(src, dst, shift, line, outputMinimum, outputMaximum, g_aiTr8[trType][0]);
}
void fastForwardTr_B16(const int trType, const int *src, int *dst, int shift, int line) { forwardMatrixMult<16>(src, dst, shift, line, g_aiTr16[trType][0]); }
void fastInverseTr_B16(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum) {
  inverseMatrixMult<16>(src, dst, shift, line, outputMinimum, outputMaximum, g_aiTr16[trType][0]);
}
void fastForwardTr_B32(const int trType, const int *src, int *dst, int shift, int line) { forwardMatrixMult<32>(src, dst, shift, line, g_aiTr32[trType][0]); }
void fastInverseTr_B32(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum) {
  inverseMatrixMult<32>(src, dst, shift, line, outputMinimum, outputMaximum, g_aiTr32[trType][0]);
}
void fastForwardTr_B64(const int trType, const int *src, int *dst, int shift, int line) { forwardMatrixMult<64>(src, dst, shift, line, g_aiTr64[trType][0]); }
void fastInverseTr_B64(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum) {
  inverseMatrixMult<64>(src, dst, shift, line, outputMinimum, outputMaximum, g_aiTr64[trType][0]);
}


int g_aiTr4[4][4][4];
int g_aiTr8[4][8][8];
int g_aiTr16[4][16][16];
int g_aiTr32[4][32][32];
int g_aiTr64[4][64][64];


void initTransROM() {
  const double PI = 3.14159265358979323846;
  for (int i = 1; i < 6; i++) {
    const unsigned int c = 2 << i;
    const double s = sqrt((double) c) * 64;
    int *iT = nullptr;

    switch (i) {
      case 1:
        iT = g_aiTr4[0][0];
        break;
      case 2:
        iT = g_aiTr8[0][0];
        break;
      case 3:
        iT = g_aiTr16[0][0];
        break;
      case 4:
        iT = g_aiTr32[0][0];
        break;
      case 5:
        iT = g_aiTr64[0][0];
        break;
      default:
        break;
    }

    for (unsigned int k = 0; k < c; k++) {
      for (unsigned int n = 0; n < c; n++) {
        double w0, v;

        // DCT-II
        w0 = k == 0 ? sqrt(0.5) : 1;
        v = cos(PI * (n + 0.5) * k / c) * w0 * sqrt(2.0 / c);
        iT[DCT2 * c * c + k * c + n] = (int) (s * v + (v > 0 ? 0.5 : -0.5));

        // DCT-VIII
        v = cos(PI * (k + 0.5) * (n + 0.5) / (c + 0.5)) * sqrt(2.0 / (c + 0.5));
        iT[DCT8 * c * c + k * c + n] = (int) (s * v + (v > 0 ? 0.5 : -0.5));

        // DST-VII
        v = sin(PI * (k + 0.5) * (n + 1) / (c + 0.5)) * sqrt(2.0 / (c + 0.5));
        iT[DST7 * c * c + k * c + n] = (int) (s * v + (v > 0 ? 0.5 : -0.5));

        // Hadamard
        iT[HADA * c * c + k * c + n] = (std::popcount(k & n) & 1) ? -1 : 1;
      }
    }
  }
}
