
#include <algorithm>
#include <cmath>

#include "bitStream.h"
#include "encoder.h"
#include "picHeader.h"


PicHeader::PicHeader() : m_picSize(), m_blkSize(), m_bitDepth(0), m_qp(0), m_qtDepth(0), m_trCoeffBitDepth(0), m_quantMethod(0), m_frmSize(), m_qIdxBitDepth(0) {}


PicHeader::PicHeader(const EncPars &_ep) :
    m_picSize(), m_blkSize(_ep.blockSize), m_bitDepth(_ep.bitDepth), m_qp(_ep.qp), m_qtDepth(_ep.qtDepth), m_trCoeffBitDepth(_ep.trCoeffBitDepth),
    m_quantMethod(_ep.quantMethod ? _ep.quantMethod - 1 : 0), m_frmSize(), m_qIdxBitDepth(16) {}


void PicHeader::setPicSize(const Size &_ps) {
  m_picSize = _ps;
  xCheckAndSetDerived();
}


void PicHeader::write(OByteStream &_bs) const {
  if (!m_picSize.numSamples()) {
    ERROR("Trying to write invalid picture header.");
  }
  OBitStream bitStream(_bs);
  bitStream.addBits(m_picSize.w - 1, 16);
  bitStream.addBits(m_picSize.h - 1, 16);
  bitStream.addBits((m_blkSize.w >> 2) - 1, 6);
  bitStream.addBits((m_blkSize.h >> 2) - 1, 6);
  bitStream.addBits(m_bitDepth - 8, 3);
  bitStream.addBits(m_qp + 6 * (m_bitDepth - 8), 7);
  bitStream.addBits(m_qtDepth, 3);
  bitStream.addBits(m_trCoeffBitDepth - 8, 5);
  bitStream.addBits(m_quantMethod, 2);
  bitStream.flush();
}


void PicHeader::read(IByteStream &_bs) {
  IBitStream bitStream(_bs);
  m_picSize.w = bitStream.getBits<int>(16) + 1;
  m_picSize.h = bitStream.getBits<int>(16) + 1;
  m_blkSize.w = (bitStream.getBits<int>(6) + 1) << 2;
  m_blkSize.h = (bitStream.getBits<int>(6) + 1) << 2;
  m_bitDepth = bitStream.getBits<int>(3) + 8;
  m_qp = bitStream.getBits<int>(7) - 6 * (m_bitDepth - 8);
  m_qtDepth = bitStream.getBits<int>(3);
  m_trCoeffBitDepth = bitStream.getBits<int>(5) + 8;
  m_quantMethod = bitStream.getBits<int>(2);
  bitStream.flush();
  xCheckAndSetDerived();
}


void PicHeader::xCheckAndSetDerived() {
  //===== check =====
  if (!(m_picSize > Size() && m_picSize <= Size(1 << 16, 1 << 16))) {
    ERROR("Invalid picture size (" << m_picSize << "). "
                                   << "Valid range is [1;2^16]x[1;2^16].");
  }

  //===== set derived data =====
  m_frmSize.w = (m_picSize.w + m_blkSize.w - 1) / m_blkSize.w * m_blkSize.w;
  m_frmSize.h = (m_picSize.h + m_blkSize.h - 1) / m_blkSize.h * m_blkSize.h;
  m_qIdxBitDepth = 16;
}
