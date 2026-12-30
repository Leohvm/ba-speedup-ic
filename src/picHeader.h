
#pragma once

#include "block.h"
#include "byteStream.h"
#include "predTransSpec.h"


struct EncPars;
class PicHeader {
public:
  PicHeader();
  PicHeader(const EncPars &_ep);

  void setPicSize(const Size &_ps);
  void write(OByteStream &_bs) const;
  void read(IByteStream &_bs);

  const Size &picSize() const { return m_picSize; }
  const Size &frmSize() const { return m_frmSize; }
  const Size &blkSize() const { return m_blkSize; }
  int bitDepth() const { return m_bitDepth; }
  int qp() const { return m_qp; }
  int qtDepth() const { return m_qtDepth; }
  int trCoeffBitDepth() const { return m_trCoeffBitDepth; }
  int qIdxBitDepth() const { return m_qIdxBitDepth; }
  int quantMethod() const { return m_quantMethod; }

private:
  void xCheckAndSetDerived();

private:
  // main
  Size m_picSize;
  Size m_blkSize;
  int m_bitDepth;
  int m_qp;
  int m_qtDepth;
  int m_trCoeffBitDepth;
  int m_quantMethod;

  // derived or fixed
  Size m_frmSize;
  int m_qIdxBitDepth;
};
