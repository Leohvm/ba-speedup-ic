#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <limits>
#include <unordered_map>

#include "gradient.h"
// 45° -> 0° -> -45° -> -90° -> -135°
const int g_angLeftTable[33] = {32, 29, 26, 23, 20, 18, 16, 14, 12, 10, 8, 6, 4, 3, 2, 1, 0, -1, -2, -3, -4, -6, -8, -10, -12, -14, -16, -18, -20, -23, -26, -29, 100000};
const int g_angTopTable[33] = {-32, -29, -26, -23, -20, -18, -16, -14, -12, -10, -8, -6, -4, -3, -2, -1, 0, 1, 2, 3, 4, 6, 8, 10, 12, 14, 16, 18, 20, 23, 26, 29, 32};


Gradient::Gradient() :
    m_gradientX(0), m_gradientY(0), m_gradientAngle(0.0f), m_magnitude(0.0f), m_availBlks(nullptr), m_recImg(nullptr), m_orgImg(nullptr), m_ctxBlock(nullptr), m_ctxMemory(nullptr), m_blkSize(),
    m_maxVal(0), m_midGray(0), m_histogram{} {}

void Gradient::initPicture(const PicHeader &_ph, const AvailableBlocks &_avail, const Block &_recImg, const Block &_orgImg) {
  m_availBlks = &_avail;
  m_recImg = &_recImg;
  m_orgImg = &_orgImg;
  m_blkSize = _ph.blkSize();
  m_maxVal = (1 << _ph.bitDepth()) - 1;
  m_midGray = 1 << (_ph.bitDepth() - 1);
  m_border[UNF][TOP].resize(2 * m_blkSize.w + 1);
  m_border[FIL][TOP].resize(2 * m_blkSize.w + 1);
  m_border[UNF][LFT].resize(2 * m_blkSize.h + 1);
  m_border[FIL][LFT].resize(2 * m_blkSize.h + 1);
}

void Gradient::uninit() {
  m_availBlks = nullptr;
  m_recImg = nullptr;
  m_ctxBlock = nullptr;
  delete[] m_ctxMemory;
  m_ctxMemory = nullptr;
  m_blkSize = Size();
  m_maxVal = 0;
  m_midGray = 0;
}

void Gradient::initGradient(const Pos &pos) {
  xBuildContextWindow(pos);
  xResetHistogram();
}

void Gradient::calculateGradient(const Pos &_pos, const bool useSobel, const bool useEVangle) {
  int Gx = 0;
  int Gy = 0;
  double angle = 0;
  double magnitude = 0;
  // calculate Gradient
  if (useSobel) {
    xComputeSobel(*m_ctxBlock, _pos, Gx, Gy);
  } else {
    xComputePrewitt(*m_ctxBlock, _pos, Gx, Gy);
  }
  if (useEVangle) {
    double v1 = 2 * Gx * Gy;
    double v2 = Gx * Gx - Gy * Gy;
    angle = (std::atan2(v1, v2) * 90) / M_PI; // 2 theta => 180 -> 90
  } else {
    angle = (std::atan2((double) Gy, (double) Gx) * 180) / M_PI;
  }
  if (angle < -135) {
    angle += 180;
  }
  if (angle > 45) {
    angle -= 180;
  }
  magnitude = std::sqrt(Gx * Gx + Gy * Gy);
  // save Data
  m_gradientX = Gx;
  m_gradientY = Gy;
  m_gradientAngle = angle;
  m_magnitude = magnitude;
}

void Gradient::calculateAllGradients(const bool useSobel, const bool useEVangle) {
  for (int y = 1; y < m_blkSize.h + 1; y++) {
    for (int x = 1; x < m_blkSize.w + 1; x++) {
      calculateGradient(Pos(x, y), useSobel, useEVangle);
      double angleF = getAngle();
      int angle = getIntAngle();
      bool isVerMode;
      (angleF >= -45 && angleF <= 45) ? isVerMode = false : isVerMode = true;
      int mode = xAngleToMode(angle, isVerMode);
      m_histogram[mode]++;
    }
  }
  xBuildHistogram();
}

int Gradient::getIntAngle() const {
  int intAngle = 0;
  if (m_gradientAngle >= -45.0f) {
    // 45° <-> -45°
    double rad = m_gradientAngle * M_PI / 180.0f;
    intAngle = (int) std::round(std::tan(rad) * 32.0);
  } else {
    // -45° <-> -135°
    double rad = (m_gradientAngle + 90) * M_PI / 180.0f;
    intAngle = -(int) std::round(std::tan(rad) * 32.0);
  }
  return intAngle;
}

double Gradient::getAngle() const { return m_gradientAngle; }

int Gradient::getMagnitude() const { return (int) m_magnitude; }

const std::array<int, 65> &Gradient::getHistogram() const { return m_histogram; }

void Gradient::xBuildContextWindow(const Pos &_pos) {
  int w = m_blkSize.w + 2;
  int h = m_blkSize.h + 2;
  int32_t *mem = new int32_t[w * h];
  memset(mem, 0, w * h * sizeof(int32_t));
  // Copy rest of org_Block
  for (int k = 0; k < h; k++) {
    for (int j = 0; j < w; j++) {
      Pos curPos = Pos(k, j) + _pos - Pos(1, 1);
      if (!(curPos >= Pos() && curPos <= m_recImg->size())) {
        mem[k * w + j] = m_midGray;
      } else {
        mem[k * w + j] = m_orgImg->data(curPos)[0];
      }
    }
  }
  m_ctxBlock = new Block(Size(w, h), mem);
  m_ctxMemory = mem;
}

int Gradient::xAngleToMode(int angle, bool isVerMode) {
  int bestMode = 0;
  int bestDiff = INT_MAX;
  for (int mode = 0; mode < 33; mode++) {
    // checks modes 2-34
    if (!isVerMode) {
      int diffPos = abs(angle - g_angLeftTable[mode]);
      if (diffPos < bestDiff) {
        bestDiff = diffPos;
        bestMode = mode;
      }
    } else {
      // checks modes 35-66 (negative modes thus sign changed)
      int diffNeg = abs(angle - g_angTopTable[mode]);
      if (diffNeg < bestDiff) {
        bestDiff = diffNeg;
        bestMode = mode + 31;
      }
    }
  }
  return bestMode;
}

void Gradient::xComputeSobel(const Block &_blk, const Pos &_pos, int &Gx, int &Gy) {
  int gx = -_blk.data(_pos + POS_TL)[0] + _blk.data(_pos + POS_TL)[2] - 2 * _blk.data(_pos + POS_CL)[0] + 2 * _blk.data(_pos + POS_CL)[2] - _blk.data(_pos + POS_BL)[0] + _blk.data(_pos + POS_BL)[2];
  int gy = -_blk.data(_pos + POS_TL)[0] - 2 * _blk.data(_pos + POS_TL)[1] - _blk.data(_pos + POS_TL)[2] + _blk.data(_pos + POS_BL)[0] + 2 * _blk.data(_pos + POS_BL)[1] + _blk.data(_pos + POS_BL)[2];
  Gx = gx;
  Gy = gy;
}
void Gradient::xComputePrewitt(const Block &_blk, const Pos &_pos, int &Gx, int &Gy) {
  int gx = +_blk.data(_pos + POS_TL)[0] - _blk.data(_pos + POS_TL)[2] + _blk.data(_pos + POS_CL)[0] - _blk.data(_pos + POS_CL)[2] + _blk.data(_pos + POS_BL)[0] - _blk.data(_pos + POS_BL)[2];

  int gy = +_blk.data(_pos + POS_TL)[0] + _blk.data(_pos + POS_TL)[1] + _blk.data(_pos + POS_TL)[2] - _blk.data(_pos + POS_BL)[0] - _blk.data(_pos + POS_BL)[1] - _blk.data(_pos + POS_BL)[2];
  Gx = gx;
  Gy = gy;
}

void Gradient::xBuildHistogram() {
  // sortes m_histogram by indices
  const auto &hist_values = m_histogram;
  std::array<int, 65> hist_index;
  for (int i = 0; i < 65; i++) {
    hist_index[i] = i;
  }
  std::ranges::sort(hist_index.begin(), hist_index.end(), [&](int a, int b) {
    return hist_values[a] > hist_values[b]; // Descending by value
  });
  m_histogram = hist_index;
}

void Gradient::xResetHistogram() { m_histogram = {}; }
