
#pragma once

#include "block.h"
#include "byteStream.h"
#include "entropyCoding.h"
#include "image.h"
#include "picHeader.h"
#include "prediction.h"
#include "quantization.h"
#include "transform.h"


class Decoder {
public:
  Decoder();
  size_t decodePicture(std::istream &_is);
  Image getRecPic(const ImgFormat &_fmt) const;

private:
  void xInitPicture(std::istream &_is);
  size_t xFinishPicture();
  void xDecodeQtBlock(const Pos &_pos, const int _depth);
  void xDecodeBlock(const Pos &_pos);

private:
  PicHeader m_picHeader;
  IByteStream m_byteStream;
  EntropyDecoder m_entropyDec;
  Prediction m_prediction;
  Transform m_transform;
  Quantizer m_quantizer;
  AvailableBlocks m_availBlks;
  Block m_recPic;
  Block m_brdBlk; // border as block
  Block m_prdBlk; // prediction block
  Block m_tmpBlk;
  Block m_trqBlk;
};
