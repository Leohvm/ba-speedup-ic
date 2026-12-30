
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "prediction.h"


AvailableBlocks::AvailableBlocks() : m_mask(), m_prdMode(), m_maxPos(), m_stride(0) {}


void AvailableBlocks::initPicture(const PicHeader &_ph) {
  const Size frmSize = _ph.frmSize();
  m_maxPos = Pos(frmSize.w, frmSize.h);
  m_stride = ((int64_t) frmSize.w + 3) >> 2;
  const int64_t maskSize = (((int64_t) frmSize.h + 3) >> 2) * m_stride;
  m_mask.clear();
  m_prdMode.clear();
  m_mask.resize(maskSize, 0);
  m_prdMode.resize(maskSize, 0);
}


void AvailableBlocks::setAvailable(const Pos &_pos, const Size &_size) {
  for (int y = 0; y < _size.h; y += 4)
    for (int x = 0; x < _size.w; x += 4)
      m_mask[xPos2Idx(_pos + Pos(x, y))] = 1;
}


void AvailableBlocks::setIPredMode(const Pos &_pos, const Size &_size, const int pid) {
  for (int y = 0; y < _size.h; y += 4)
    for (int x = 0; x < _size.w; x += 4)
      m_prdMode[xPos2Idx(_pos + Pos(x, y))] = pid;
}


bool AvailableBlocks::isAvailable(const Pos &_pos) const {
  if (_pos >= Pos(0, 0) && _pos < m_maxPos)
    return m_mask[xPos2Idx(_pos)];
  return false;
}


bool AvailableBlocks::isAvailable(const Pos &_pos, const Size &_size) const {
  for (int y = 0; y < _size.h; y += 4)
    for (int x = 0; y < _size.w; x += 4)
      if (!isAvailable(_pos + Pos(x, y)))
        return false;
  return true;
}


int AvailableBlocks::getIPredMode(const Pos &_pos) const {
  if (isAvailable(_pos))
    return m_prdMode[xPos2Idx(_pos)];
  return -1;
}


int AvailableBlocks::xPos2Idx(const Pos &_pos) const { return (_pos.y >> 2) * m_stride + (_pos.x >> 2); }


IPredMode::IPredMode() : m_blkSize(), m_brdSize(), m_predMat(nullptr), m_maxValue(0) {}

void IPredMode::init(const Size &_blkSize, const int _bd, const PredMat *_pmat) {
  const Size brdSize = PredMat::brdSize(_blkSize);
  if (!_pmat) {
    ERROR("No prediction matrix provided.");
  }
  if (_pmat->blkSize() != _blkSize) {
    ERROR("Block size of given prediction matrix (" << _pmat->blkSize() << ") doesn't match block size (" << _blkSize << ").");
  }
  if (_pmat->brdSize() != brdSize) {
    ERROR("Border size of given prediction matrix (" << _pmat->brdSize() << ") doesn't match border size (" << brdSize << ").");
  }
  m_blkSize = _blkSize;
  m_brdSize = brdSize;
  m_predMat = _pmat;
  m_maxValue = (1 << _bd) - 1;
}

void IPredMode::uninit() {
  m_blkSize = Size();
  m_brdSize = Size();
  m_predMat = nullptr;
  m_maxValue = 0;
}

Block &IPredMode::predBlock(const Block &_brd, Block &_blk) const {
  if (m_brdSize != _brd.size()) {
    ERROR("Border block size (" << _brd.size() << ") does not match expected size of " << m_brdSize);
  }
  if (m_blkSize != _blk.size()) {
    ERROR("Block size (" << _blk.size() << ") does not match expected block size of " << m_blkSize);
  }
  const int *matRow = m_predMat->prdMat();
  int *outDat = _blk.data();
  for (int y = 0; y < m_blkSize.h; y++, outDat += _blk.stride())
    for (int x = 0; x < m_blkSize.w; x++, matRow += m_brdSize.w)
      outDat[x] = xCalcSample(_brd.data(), matRow);
  return _blk;
}


Block IPredMode::predBlock(const Block &_brd) const {
  Block blk(m_blkSize);
  predBlock(_brd, blk);
  return blk;
}


int IPredMode::xCalcSample(const int *_brd, const int *_prow) const {
  const int shift = m_predMat->shift();
  int64_t sum = (1 << shift) >> 1;
  for (int k = 0; k < m_brdSize.w; k++)
    sum += (int64_t) _brd[k] * (int64_t) _prow[k];
  return (int) std::max<int64_t>(0, std::min<int64_t>(m_maxValue, sum >> shift));
}


const int g_weak4TapFilter[32][4] = {
    {0, 64, 0, 0},    {-1, 64, 1, 0},   {-3, 65, 3, -1},  {-3, 63, 5, -1},  {-4, 63, 6, -1},  {-5, 62, 9, -2},  {-5, 60, 11, -2}, {-5, 58, 13, -2},
    {-6, 57, 16, -3}, {-6, 55, 18, -3}, {-7, 54, 21, -4}, {-7, 52, 23, -4}, {-6, 48, 26, -4}, {-7, 47, 29, -5}, {-6, 43, 32, -5}, {-6, 41, 34, -5},
    {-5, 37, 37, -5}, {-5, 34, 41, -6}, {-5, 32, 43, -6}, {-5, 29, 47, -7}, {-4, 26, 48, -6}, {-4, 23, 52, -7}, {-4, 21, 54, -7}, {-3, 18, 55, -6},
    {-3, 16, 57, -6}, {-2, 13, 58, -5}, {-2, 11, 60, -5}, {-2, 9, 62, -5},  {-1, 6, 63, -4},  {-1, 5, 63, -3},  {-1, 3, 65, -3},  {0, 1, 64, -1},
};

const int g_IntraFilter[32][6] = {
    {0, 0, 256, 0, 0, 0}, //  0/32 position
    {0, -4, 253, 9, -2, 0}, //  1/32 position
    {1, -7, 249, 17, -4, 0}, //  2/32 position
    {1, -10, 245, 25, -6, 1}, //  3/32 position
    {1, -13, 241, 34, -8, 1}, //  4/32 position
    {2, -16, 235, 44, -10, 1}, //  5/32 position
    {2, -18, 229, 53, -12, 2}, //  6/32 position
    {2, -20, 223, 63, -14, 2}, //  7/32 position
    {2, -22, 217, 72, -15, 2}, //  8/32 position
    {3, -23, 209, 82, -17, 2}, //  9/32 position
    {3, -24, 202, 92, -19, 2}, // 10/32 position
    {3, -25, 194, 101, -20, 3}, // 11/32 position
    {3, -25, 185, 111, -21, 3}, // 12/32 position
    {3, -26, 178, 121, -23, 3}, // 13/32 position
    {3, -25, 168, 131, -24, 3}, // 14/32 position
    {3, -25, 159, 141, -25, 3}, // 15/32 position
    {3, -25, 150, 150, -25, 3}, // half-pel position
    {3, -25, 141, 159, -25, 3}, //  17/32 position
    {3, -24, 131, 168, -25, 3}, //  18/32 position
    {3, -23, 121, 178, -26, 3}, //  19/32 position
    {3, -21, 111, 185, -25, 3}, //  20/32 position
    {3, -20, 101, 194, -25, 3}, //  21/32 position
    {2, -19, 92, 202, -24, 3}, //  22/32 position
    {2, -17, 82, 209, -23, 3}, //  23/32 position
    {2, -15, 72, 217, -22, 2}, //  24/32 position
    {2, -14, 63, 223, -20, 2}, //  25/32 position
    {2, -12, 53, 229, -18, 2}, //  26/32 position
    {1, -10, 44, 235, -16, 2}, // 27/32 position
    {1, -8, 34, 241, -13, 1}, // 28/32 position
    {1, -6, 25, 245, -10, 1}, // 29/32 position
    {0, -4, 17, 249, -7, 1}, // 30/32 position
    {0, -2, 9, 253, -4, 0}, // 31/32 position
};

const int g_angTable[32] = {0, 1, 2, 3, 4, 6, 8, 10, 12, 14, 16, 18, 20, 23, 26, 29, 32, 35, 39, 45, 51, 57, 64, 73, 86, 102, 128, 171, 256, 341, 512, 1024};
const int g_invAngTable[32] = {0,   16384, 8192, 5461, 4096, 2731, 2048, 1638, 1365, 1170, 1024, 910, 819, 712, 630, 565,
                               512, 468,   420,  364,  321,  287,  256,  224,  191,  161,  128,  96,  64,  48,  32,  16}; // (512 * 32) / Angle
const uint8_t g_aucIntraFilter[8] = {
    24, //   1xn
    24, //   2xn
    24, //   4xn
    14, //   8xn
    2, //  16xn
    0, //  32xn
    0, //  64xn
    0 // 128xn
};


Prediction::Prediction() : m_availBlks(nullptr), m_recImg(nullptr), m_blkSize(), m_maxVal(0), m_midGray(0) {}


void Prediction::initPicture(const PicHeader &_ph, const AvailableBlocks &_avail, const Block &_recImg) {
  m_availBlks = &_avail;
  m_recImg = &_recImg;
  m_blkSize = _ph.blkSize();
  m_maxVal = (1 << _ph.bitDepth()) - 1;
  m_midGray = 1 << (_ph.bitDepth() - 1);
  m_border[UNF][TOP].resize(2 * m_blkSize.w + 1);
  m_border[FIL][TOP].resize(2 * m_blkSize.w + 1);
  m_border[UNF][LFT].resize(2 * m_blkSize.h + 1);
  m_border[FIL][LFT].resize(2 * m_blkSize.h + 1);
}


void Prediction::uninit() {
  m_availBlks = nullptr;
  m_recImg = nullptr;
  m_blkSize = Size();
  m_maxVal = 0;
  m_midGray = 0;
}


void Prediction::initPred(const Pos &pos) {
  xFillBorder(pos);
  xFilterBorder();
}


Block Prediction::predBlock(const int mode, const bool allowPDPC) { return xPred(allowPDPC, mode); }


void Prediction::xFillBorder(const Pos &_pos) {
  if (!(_pos >= Pos() && _pos + m_blkSize <= m_recImg->size())) {
    ERROR("Specified block lies (at least partly) outside image area.");
  }
  std::vector<int32_t> &desTop = m_border[UNF][TOP];
  std::vector<int32_t> &desLft = m_border[UNF][LFT];
  const int totTop = 2 * m_blkSize.w + 1;
  const int totLft = 2 * m_blkSize.h + 1;
  if (_pos.x && _pos.y) {
    const bool trAvail = m_availBlks->isAvailable(_pos + Pos(m_blkSize.w, -1));
    const bool blAvail = m_availBlks->isAvailable(_pos + Pos(-1, m_blkSize.h));
    const int numTop = trAvail ? totTop : m_blkSize.w + 1;
    const int numLft = blAvail ? totLft : m_blkSize.h + 1;
    const int32_t *srcTop = m_recImg->data(_pos - Pos(1, 1));
    const int32_t *srcLft = srcTop;
    for (int k = 0; k < numTop; k++)
      desTop[k] = srcTop[k];
    for (int k = numTop; k < totTop; k++)
      desTop[k] = desTop[k - 1];
    for (int k = 0; k < numLft; k++, srcLft += m_recImg->stride())
      desLft[k] = *srcLft;
    for (int k = numLft; k < totLft; k++)
      desLft[k] = desLft[k - 1];
  } else if (_pos.y) {
    const bool trAvail = m_availBlks->isAvailable(_pos + Pos(m_blkSize.w, -1));
    const int numTop = trAvail ? totTop : m_blkSize.w + 1;
    const int32_t *srcTop = m_recImg->data(_pos - Pos(0, 1));
    desTop[0] = srcTop[0];
    for (int k = 1; k < numTop; k++)
      desTop[k] = srcTop[k - 1];
    for (int k = numTop; k < totTop; k++)
      desTop[k] = desTop[k - 1];
    for (int k = 0; k < totLft; k++)
      desLft[k] = desTop[0];
  } else if (_pos.x) {
    const bool blAvail = m_availBlks->isAvailable(_pos + Pos(-1, m_blkSize.h));
    const int numLft = blAvail ? totLft : m_blkSize.h + 1;
    const int32_t *srcLft = m_recImg->data(_pos - Pos(1, 0));
    for (int k = 0; k < totTop; k++)
      desTop[k] = srcLft[0];
    desLft[0] = srcLft[0];
    for (int k = 1; k < numLft; k++, srcLft += m_recImg->stride())
      desLft[k] = *srcLft;
    for (int k = numLft; k < totLft; k++)
      desLft[k] = desLft[k - 1];
  } else {
    for (int k = 0; k < totTop; k++)
      desTop[k] = m_midGray;
    for (int k = 0; k < totLft; k++)
      desLft[k] = m_midGray;
  }
}


void Prediction::xFilterBorder() {
  const std::vector<int32_t> &srcTop = m_border[UNF][TOP];
  const std::vector<int32_t> &srcLft = m_border[UNF][LFT];
  std::vector<int32_t> &desTop = m_border[FIL][TOP];
  std::vector<int32_t> &desLft = m_border[FIL][LFT];

  const int totTopM1 = 2 * m_blkSize.w;
  const int totLftM1 = 2 * m_blkSize.h;
  const int32_t topLft = (srcTop[0] + srcTop[1] + srcLft[0] + srcLft[1] + 2) >> 2;

  desTop[0] = topLft;
  for (int k = 1; k < totTopM1; k++)
    desTop[k] = (srcTop[k - 1] + 2 * srcTop[k] + srcTop[k + 1] + 2) >> 2;
  desTop[totTopM1] = srcTop[totTopM1];

  desLft[0] = topLft;
  for (int k = 1; k < totLftM1; k++)
    desLft[k] = (srcLft[k - 1] + 2 * srcLft[k] + srcLft[k + 1] + 2) >> 2;
  desLft[totLftM1] = srcLft[totLftM1];
}


Block Prediction::xPred_Planar(const std::vector<int32_t> *border, const bool pdpc) {
  const int w = m_blkSize.w;
  const int h = m_blkSize.h;
  const int log2W = floor_log2(w);
  const int log2H = floor_log2(h);

  static constexpr int maxSize = 256;
  int lft[maxSize + 1] = {}, top[maxSize + 1] = {}, btm[maxSize], rgt[maxSize];

  for (int k = 0; k <= w; k++)
    top[k] = border[TOP][k + 1];
  for (int k = 0; k <= h; k++)
    lft[k] = border[LFT][k + 1];

  const int32_t btmLft = lft[h];
  const int32_t topRgt = top[w];
  for (int k = 0; k < w; k++) {
    btm[k] = btmLft - top[k];
    top[k] = top[k] << log2H;
  }
  for (int k = 0; k < h; k++) {
    rgt[k] = topRgt - lft[k];
    lft[k] = lft[k] << log2W;
  }

  const int32_t offset = 1 << (log2W + log2H);
  const int32_t shift = 1 + log2W + log2H;
  Block prdBlk(m_blkSize);
  for (int y = 0; y < h; y++) {
    int32_t horPrd = lft[y];
    int32_t *desRow = prdBlk[y];
    for (int x = 0; x < w; x++) {
      horPrd += rgt[y];
      top[x] += btm[x];

      int32_t verPrd = top[x];
      desRow[x] = ((horPrd << log2H) + (verPrd << log2W) + offset) >> shift;
    }
  }

  if (pdpc)
    xPDPC_PlnDC(border, prdBlk);
  return prdBlk;
}


Block Prediction::xPred_DC(const std::vector<int32_t> *border, const bool pdpc) {
  int32_t numS = m_blkSize.w + m_blkSize.h;
  int32_t dcVal = numS >> 1;
  for (int k = 1; k <= m_blkSize.w; k++)
    dcVal += border[TOP][k];
  for (int k = 1; k <= m_blkSize.h; k++)
    dcVal += border[LFT][k];
  dcVal /= numS;
  Block prdBlk(m_blkSize);
  prdBlk = dcVal;
  if (pdpc)
    xPDPC_PlnDC(border, prdBlk);
  return prdBlk;
}


Block Prediction::xPred(const bool allowPDPD, const int predMode) {
  //----- set parameters -----
  const bool isVerMode = (predMode >= 34); // m_ipaParam.isModeVer;
  const int intraPredAngleMode = (isVerMode ? predMode - 50 : -(predMode - 18));
  const int absAngMode = abs(intraPredAngleMode);
  const int signAng = intraPredAngleMode < 0 ? -1 : 1;
  const int absAng = g_angTable[absAngMode];
  const int absInvAngle = g_invAngTable[absAngMode]; // m_ipaParam.absInvAngle;
  const int intraPredAngle = signAng * absAng; // m_ipaParam.intraPredAngle;
  bool applyPDPD = allowPDPD; // m_ipaParam.applyPDPC
  int angularScale = -1; // m_ipaParam.angularScale
  bool interpolFlag = false; // m_ipaParam.interpolationFlag
  int borderType = UNF; // m_ipaParam.refFilterFlag
  if (predMode == 0) {
    borderType = (m_blkSize.numSamples() > 32 ? FIL : UNF);
  } else if (predMode > 1) {
    if (intraPredAngleMode < 0) {
      applyPDPD = false;
    } else if (intraPredAngleMode > 0) {
      const int sideSize = isVerMode ? m_blkSize.h : m_blkSize.w;
      const int maxScale = 2;
      angularScale = std::min(maxScale, floor_log2(sideSize) - (floor_log2(3 * absInvAngle - 2) - 8));
      applyPDPD &= (angularScale >= 0);
    }

    const int diff = std::min<int>(abs(predMode - 18), abs(predMode - 50));
    const int log2Size = (floor_log2(m_blkSize.w) + floor_log2(m_blkSize.h)) >> 1;
    if (diff > g_aucIntraFilter[log2Size]) {
      const bool isRefFilter = (0 == (absAng & 0x1F));
      borderType = isRefFilter ? FIL : UNF;
      interpolFlag = !isRefFilter;
    }
  }

  //----- set border -----
  const std::vector<int32_t> *border = m_border[borderType];

  //----- planar and dc -----
  if (predMode == 0) {
    return xPred_Planar(border, applyPDPD);
  } else if (predMode == 1) {
    return xPred_DC(border, applyPDPD);
  }

  //----- angular prediction -----
  static constexpr int maxSize = 256;
  int32_t refTop[2 * maxSize + 5 + 33] = {}, refLft[2 * maxSize + 5 + 33] = {};
  int32_t *refMain = nullptr;
  int32_t *refSide = nullptr;
  int w = m_blkSize.w;
  int h = m_blkSize.h;

  // initialize main and side reference arrays
  if (intraPredAngle < 0) {
    ::memcpy(refTop + h + 1, border[TOP].data(), sizeof(int32_t) * (w + 2 + 1));
    ::memcpy(refLft + w + 1, border[LFT].data(), sizeof(int32_t) * (h + 2 + 1));
    refMain = isVerMode ? refTop + h + 1 : refLft + w + 1;
    refSide = isVerMode ? refLft + w + 1 : refTop + h + 1;

    const int sideSize = isVerMode ? h : w;
    for (int k = -(sideSize + 1); k <= -1; k++) {
      const int frac32precision = (-k * absInvAngle + 8) >> 4;
      const int intpel = frac32precision >> 5;
      const int fracpel = frac32precision & 31;

      const int leftMinus1 = refSide[Clip3(0, sideSize + 2, intpel - 1)];
      const int left = refSide[Clip3(0, sideSize + 2, intpel)];
      const int right = refSide[Clip3(0, sideSize + 2, intpel + 1)];
      const int rightPlus1 = refSide[Clip3(0, sideSize + 2, intpel + 2)];

      const int *f = g_weak4TapFilter[fracpel];
      int v = (f[0] * leftMinus1 + f[1] * left + f[2] * right + f[3] * rightPlus1 + 32) >> 6;
      refMain[k] = Clip3(0, m_maxVal, v);
    }
  } else {
    ::memcpy(refTop + 1, border[TOP].data(), sizeof(int32_t) * (2 * w + 1));
    ::memcpy(refLft + 1, border[LFT].data(), sizeof(int32_t) * (2 * h + 1));
    refTop[0] = refTop[1];
    refLft[0] = refLft[1];
    refMain = isVerMode ? refTop + 1 : refLft + 1;
    refSide = isVerMode ? refLft + 1 : refTop + 1;

    const int maxIndex = 6;
    const int refLength = isVerMode ? 2 * w : 2 * h;
    const int val = refMain[refLength];
    for (int z = 1; z <= (maxIndex + 1); z++) {
      refMain[refLength + z] = val;
    }
  }

  if (!isVerMode) {
    std::swap(w, h);
  }

  Block prdBlock(m_blkSize);
  Block tmpBlock(Size(m_blkSize.h, m_blkSize.w));
  Block &desBlock = isVerMode ? prdBlock : tmpBlock;
  if (intraPredAngle == 0) // pure ver/hor
  {
    if (applyPDPD) {
      const int scale = (floor_log2(w) + floor_log2(h) - 2) >> 2;
      xPDPC_HorVer(desBlock, refMain, refSide, scale);
    } else {
      for (int y = 0; y < h; y++)
        ::memcpy(desBlock[y], refMain + 1, w * sizeof(int32_t));
    }
  } else {
    const bool isIntSlope = (0 == (abs(intraPredAngle) & 0x1F));
    if (!isIntSlope) {
      xPredAngle(desBlock, refMain, intraPredAngle, interpolFlag);
    } else {
      xPredAngleCpy(desBlock, refMain, intraPredAngle);
    }

    if (applyPDPD) {
      xPDPC_Angle(desBlock, refSide, angularScale, absInvAngle);
    }
  }

  if (!isVerMode) {
    std::swap(w, h);
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++)
        prdBlock[y][x] = tmpBlock[x][y];
  }
  return prdBlock;
}


void Prediction::xPDPC_PlnDC(const std::vector<int32_t> *border, Block &prdBlk) {
  const int w = prdBlk.size().w;
  const int h = prdBlk.size().h;
  const int scale = ((floor_log2(w) - 2) + (floor_log2(h) - 2) + 2) >> 2;
  for (int y = 0; y < h; y++) {
    const int wTop = 32 >> std::min(31, ((y << 1) >> scale));
    const int32_t l = border[LFT][1 + y];
    int32_t *desRow = prdBlk[y];
    for (int x = 0; x < w; x++) {
      const int wLft = 32 >> std::min(31, ((x << 1) >> scale));
      const int32_t t = border[TOP][1 + x];
      const int32_t v = desRow[x];
      desRow[x] += ((wLft * (l - v) + wTop * (t - v) + 32) >> 6);
    }
  }
}


void Prediction::xPDPC_HorVer(Block &prdBlk, const int32_t *refMain, const int32_t *refSide, const int scale) {
  const int w = prdBlk.size().w;
  const int h = prdBlk.size().h;
  const int32_t topLft = refMain[0];
  int32_t *des = prdBlk.data();
  const size_t stride = prdBlk.stride();

  for (int y = 0; y < h; y++, des += stride) {
    memcpy(des, refMain + 1, w * sizeof(int32_t));
    const int32_t lft = refSide[1 + y];
    for (int x = 0; x < std::min(3 << scale, w); x++) {
      const int wL = 32 >> (2 * x >> scale);
      const int32_t val = des[x] + ((wL * (lft - topLft) + 32) >> 6);
      des[x] = Clip3(0, m_maxVal, val);
    }
  }
}


void Prediction::xPDPC_Angle(Block &prdBlk, const int32_t *refSide, const int scale, const int absInvAngle) {
  for (int y = 0; y < prdBlk.size().h; y++) {
    int32_t *prdRow = prdBlk[y];
    int invAngleSum = 256;
    for (int x = 0; x < std::min(3 << scale, prdBlk.size().w); x++) {
      invAngleSum += absInvAngle;
      int wL = 32 >> (2 * x >> scale);
      int left = refSide[y + (invAngleSum >> 9) + 1];
      prdRow[x] += ((wL * (left - prdRow[x]) + 32) >> 6);
    }
  }
}


void Prediction::xPredAngle(Block &prdBlk, const int32_t *refMain, const int angle, const bool interpolationFlag) {
  int intraFilter[6];
  for (int y = 0, deltaPos = angle; y < prdBlk.size().h; y++, deltaPos += angle) {
    const int deltaInt = deltaPos >> 5;
    const int deltaFrac = deltaPos & 31;
    const int *f = nullptr;
    if (!interpolationFlag) {
      f = g_IntraFilter[deltaFrac];
    } else {
      if (prdBlk.size().w >= 32 && prdBlk.size().h >= 32) {
        intraFilter[0] = 16 - (deltaFrac >> 1);
        intraFilter[1] = 64 - 3 * (deltaFrac >> 1);
        intraFilter[2] = 96 - deltaFrac;
        intraFilter[3] = 64 + deltaFrac;
        intraFilter[4] = 16 + 3 * (deltaFrac >> 1);
        intraFilter[5] = (deltaFrac >> 1);
      } else {
        intraFilter[0] = 0;
        intraFilter[1] = 64 - (deltaFrac << 1);
        intraFilter[2] = 128 - (deltaFrac << 1);
        intraFilter[3] = 64 + (deltaFrac << 1);
        intraFilter[4] = (deltaFrac << 1);
        intraFilter[5] = 0;
      }
      f = intraFilter;
    }

    int32_t p[6];
    int32_t *prdRow = prdBlk[y];
    for (int x = 0; x < prdBlk.size().w; x++) {
      p[0] = refMain[deltaInt + x - 1];
      p[1] = refMain[deltaInt + x];
      p[2] = refMain[deltaInt + x + 1];
      p[3] = refMain[deltaInt + x + 2];
      p[4] = refMain[deltaInt + x + 3];
      p[5] = refMain[deltaInt + x + 4];

      int32_t val = (f[0] * p[0] + f[1] * p[1] + f[2] * p[2] + f[3] * p[3] + f[4] * p[4] + f[5] * p[5] + 128) >> 8;
      prdRow[x] = Clip3(0, m_maxVal, val);
    }
  }
}


void Prediction::xPredAngleCpy(Block &prdBlk, const int32_t *refMain, const int angle) {
  for (int y = 0, deltaPos = angle; y < prdBlk.size().h; y++, deltaPos += angle) {
    const int deltaInt = deltaPos >> 5;
    int32_t *prdRow = prdBlk[y];
    for (int x = 0; x < prdBlk.size().w; x++) {
      prdRow[x] = refMain[x + deltaInt + 1];
    }
  }
}
