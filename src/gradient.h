
#pragma once

#include <array>
#include <vector>

#include "block.h"
#include "picHeader.h"
#include "prediction.h"


static const Pos POS_TL(-1, -1);
static const Pos POS_CL(-1, 0);
static const Pos POS_BL(-1, 1);


class Gradient {
public:
  Gradient();

  void initPicture(const PicHeader &_ph, const AvailableBlocks &_avail, const Block &_recImg, const Block &_orgImg);
  void uninit();
  void initGradient(const Pos &_pos);

  void calculateGradient(const Pos &_pos, const bool useSobel, const bool useEVangle);
  void calculateAllGradients(const bool Sobel, const bool useEVangle);

  int getIntAngle() const;
  double getAngle() const;
  int getMagnitude() const;
  const std::array<int, 65> &getHistogram() const;

private:
  void xBuildContextWindow(const Pos &_pos);
  static int xAngleToMode(int angle, bool isVerMode);
  static void xComputeSobel(const Block &_blk, const Pos &_pos, int &Gx, int &Gy);
  static void xComputePrewitt(const Block &_blk, const Pos &_pos, int &Gx, int &Gy);
  void xBuildHistogram();
  void xResetHistogram();

private:
  int m_gradientX;
  int m_gradientY;
  double m_gradientAngle;
  double m_magnitude;
  const AvailableBlocks *m_availBlks;
  const Block *m_recImg;
  const Block *m_orgImg;
  const Block *m_ctxBlock;
  int32_t *m_ctxMemory;
  Size m_blkSize;
  int m_maxVal;
  int m_midGray;
  std::array<int, 65> m_histogram;
  std::vector<int32_t> m_border[2][2]; // [UNF/FIL][TOP/LFT]
};
