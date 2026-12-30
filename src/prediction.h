
#pragma once

#include <vector>

#include "block.h"
#include "picHeader.h"
#include "predTransSpec.h"


class AvailableBlocks {
public:
  AvailableBlocks();

  void initPicture(const PicHeader &_ph);
  void setAvailable(const Pos &_pos, const Size &_size);
  void setIPredMode(const Pos &_pos, const Size &_size, const int pid);
  bool isAvailable(const Pos &_pos) const;
  bool isAvailable(const Pos &_pos, const Size &_size) const;
  int getIPredMode(const Pos &_pos) const;

private:
  int xPos2Idx(const Pos &_pos) const;

private:
  std::vector<uint8_t> m_mask;
  std::vector<int> m_prdMode;
  Pos m_maxPos;
  int m_stride;
};


class IPredMode {
public:
  IPredMode();

  void init(const Size &_blkSize, const int _bd, const PredMat *_pmat);
  void uninit();

  Block &predBlock(const Block &_brd, Block &_blk) const;
  Block predBlock(const Block &_brd) const;

private:
  int xCalcSample(const int *_brd, const int *_prow) const;

private:
  Size m_blkSize;
  Size m_brdSize;
  const PredMat *m_predMat;
  int m_maxValue;
};


static constexpr int TOP = 0;
static constexpr int LFT = 1;
static constexpr int UNF = 0;
static constexpr int FIL = 1;


class Prediction {
public:
  Prediction();

  void initPicture(const PicHeader &_ph, const AvailableBlocks &_avail, const Block &_recImg);
  void uninit();

  void initPred(const Pos &pos);
  Block predBlock(const int mode, const bool allowPDPC = true);

private:
  void xFillBorder(const Pos &_pos);
  void xFilterBorder();
  Block xPred_Planar(const std::vector<int32_t> *border, const bool pdpc);
  Block xPred_DC(const std::vector<int32_t> *border, const bool pdpc);
  Block xPred(const bool allowPDPD, const int predMode);


  void xPDPC_PlnDC(const std::vector<int32_t> *border, Block &prdBlk);
  void xPDPC_HorVer(Block &prdBlk, const int32_t *refMain, const int32_t *refSide, const int scale);
  void xPDPC_Angle(Block &prdBlk, const int32_t *refSide, const int scale, const int absInvAngle);
  void xPredAngle(Block &prdBlk, const int32_t *refMain, const int angle, const bool interpolationFlag);
  void xPredAngleCpy(Block &prdBlk, const int32_t *refMain, const int angle);

private:
  const AvailableBlocks *m_availBlks;
  const Block *m_recImg;
  Size m_blkSize;
  int m_maxVal;
  int m_midGray;
  std::vector<int32_t> m_border[2][2]; // [UNF/FIL][TOP/LFT]
};
