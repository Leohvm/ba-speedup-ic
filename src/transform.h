
#pragma once

#include "block.h"
#include "picHeader.h"
#include "predTransSpec.h"


struct EncControl;
class Transform {
public:
  Transform();

  void initPicture(const PicHeader &_ph, const EncControl *_encCtrl = nullptr);
  void uninit();

  Block transform(const Block &_inBlk, const int _tid) const;
  Block invTransform(const Block &_inBlk, const int _tid) const;
  Block hada_transform(const Block &_inBlk) const;
  Block dct2_transform(const Block &_inBlk) const;
  Block fast_hada_transform(const Block &_inBlk) const;
  Block fast_hada_sequency_transform(const Block &_inBlk) const;

private:
  int m_bd = 0;
  int m_tcBD = 0;
  int m_tcBDEnc = 0;
};


// core transforms
void fwdCoreTransform(int size, const int trType, const int *src, int *dst, int shift, int line);
void invCoreTransform(int size, const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum);

void fastForwardTr_B4(const int trType, const int *src, int *dst, int shift, int line);
void fastInverseTr_B4(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum);
void fastForwardTr_B8(const int trType, const int *src, int *dst, int shift, int line);
void fastInverseTr_B8(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum);
void fastForwardTr_B16(const int trType, const int *src, int *dst, int shift, int line);
void fastInverseTr_B16(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum);
void fastForwardTr_B32(const int trType, const int *src, int *dst, int shift, int line);
void fastInverseTr_B32(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum);
void fastForwardTr_B64(const int trType, const int *src, int *dst, int shift, int line);
void fastInverseTr_B64(const int trType, const int *src, int *dst, int shift, int line, const int outputMinimum, const int outputMaximum);

extern int g_aiTr4[4][4][4];
extern int g_aiTr8[4][8][8];
extern int g_aiTr16[4][16][16];
extern int g_aiTr32[4][32][32];
extern int g_aiTr64[4][64][64];

void initTransROM();

#define DCT2 0
#define DST7 1
#define DCT8 2
#define HADA 3
