
#pragma once


#include "block.h"
#include "entropyCoding.h"
#include "picHeader.h"
#include "tcq.h"
#include "transform.h"


struct EncControl;
class Quantizer {
public:
  Quantizer();
  ~Quantizer();

  void initPicture(const PicHeader &_ph, const EntropyCodingBase &_ec, const EncControl *_encCtrl = nullptr);
  void uninit();

  void setQPLambda(const int _qp, const double _lambda = 0.0);

  int64_t quant(Block &_blk, const bool _forceCbf1 = false, const int32_t _addCbf1 = 0, const CtxStates *_ctxStates = nullptr, int64_t *_deltaFracBits = 0);
  void dequant(Block &_blk);

public:
  static const int m_qtab[6];

private:
  struct QuantPars {
    int shift;
    int64_t mul;
    int64_t add;
    int64_t min;
    int64_t max;
    QuantPars(const int _shift, const int64_t _mul, const int64_t _add, const int _bd) : shift(_shift), mul(_mul), add(_add), min(-((int64_t(1) << _bd) >> 1)), max(-min - 1) {}
    QuantPars() : QuantPars(0, 0, 0, 0) {}
  };

private:
  int m_bitDepth;
  int m_nomTCoeffBD;
  int m_encTCoeffBD;
  int m_decTCoeffBD;
  int m_quantIdxBD;
  double m_roundOffset;
  QuantPars m_decPars;
  QuantPars m_encPars;
  TCQ *m_tcq;
};
