
#pragma once


#include "block.h"
#include "entropyCoding.h"
#include "picHeader.h"
#include "transform.h"


class TCQ {
public:
  TCQ();
  ~TCQ();

  void initPicture(const EntropyCodingBase &_ec, const PicHeader &_ph, const EncControl *_encCtrl = nullptr);
  void uninit();

  void setQPLambda(const int _qp, const double _lambda = 0.0);
  int64_t quant(Block &_blk, const bool _forceCbf1 = false, const int32_t _addCbf1 = 0, const CtxStates *_ctxStates = nullptr, int64_t *_deltaFracBits = nullptr);
  void dequant(Block &_blk);

private:
  void *p;
};
