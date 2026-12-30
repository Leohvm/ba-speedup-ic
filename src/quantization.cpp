

#include <cmath>

#include "encoder.h"
#include "quantization.h"


const int Quantizer::m_qtab[6] = {40, 45, 51, 57, 64, 72};


Quantizer::Quantizer() : m_bitDepth(0), m_nomTCoeffBD(0), m_encTCoeffBD(0), m_decTCoeffBD(0), m_quantIdxBD(0), m_roundOffset(0.0), m_decPars(), m_encPars(), m_tcq(nullptr) {}


Quantizer::~Quantizer() { delete m_tcq; }


void Quantizer::initPicture(const PicHeader &_ph, const EntropyCodingBase &_ec, const EncControl *_encCtrl) {
  uninit();

  //----- intermediate -----
  int transDim = (int) _ph.blkSize().numSamples();
  int transGain = (floor_log2(transDim - 1) >> 1) + 1; // = ceil( 0.5 * log2( N ) ) for N > 1
  int residualBD = _ph.bitDepth() + 1; // +1 due to prediction (unsigned -> signed)

  //----- general -----
  m_bitDepth = _ph.bitDepth();
  m_nomTCoeffBD = residualBD + transGain;
  m_decTCoeffBD = _ph.trCoeffBitDepth();
  m_encTCoeffBD = (_encCtrl && _encCtrl->trCoeffBitDepthEnc ? _encCtrl->trCoeffBitDepthEnc : m_decTCoeffBD);
  m_quantIdxBD = _ph.qIdxBitDepth();
  m_roundOffset = (_encCtrl ? _encCtrl->roundingOffset : 0.5);
  if (_ph.quantMethod() > 0 || (_encCtrl && _encCtrl->rdoq)) {
    m_tcq = new TCQ();
    m_tcq->initPicture(_ec, _ph, _encCtrl);
  }

  //----- qp related stuff -----
  setQPLambda(_ph.qp(), _encCtrl ? _encCtrl->lambda : 0.0);
}


void Quantizer::uninit() {
  m_bitDepth = 0;
  m_nomTCoeffBD = 0;
  m_decTCoeffBD = 0;
  m_encTCoeffBD = 0;
  m_quantIdxBD = 0;
  m_roundOffset = 0.0;
  m_decPars = QuantPars();
  m_encPars = QuantPars();
  delete m_tcq;
  m_tcq = nullptr;
}


void Quantizer::setQPLambda(const int _qp, const double _lambda) {
  const int large = (1 << 10); // sufficiently large value
  const int quantQP = _qp + 6 * (m_bitDepth - 8);
  const int qpPer = (quantQP + 6 * large) / 6 - large;
  const int64_t qpTab = m_qtab[quantQP - 6 * qpPer];

  //----- dequantization -----
  {
    // qstep = 2^( ( QP' - 4 ) / 6 ) * 2^BInc                         // QP' = QP + 6 * ( B - 8 ) ; BInc = bit depth increase for transform coefficients
    //       = 2^( ( 6 * per + rem - 4 ) / 6 ) * 2^BInc               // QP' = 6 * per + rem    [ rem in [0;5] ]
    //       = 2^( ( rem - 4 ) / 6 ) * 2^( per + BInc )
    //       = 2^( ( rem + 32 ) / 6 ) * 2^( per + BInc - 6 )          // QTAB(rem) = [ 2^( ( rem + 32 ) / 6 ) ]
    //       = QTAB(rem) >> ( 6 - per - BInc )                        // SN = 6 - per - BInc
    //       = ( QTAB(rem) << X ) >> ( SN + X )                       // choose X so that S = SN + X >= 0
    //       = ( QTAB(rem) << ( S - SN ) ) >> S                       // with S = max( 0, SN )
    const int sn = 6 - qpPer - (m_decTCoeffBD - m_nomTCoeffBD); // SN = 6 - per - BInc
    const int s = std::max<int>(0, sn); //  S = max( 0, SN )
    const int64_t mul = qpTab << (s - sn); //  m = QTAB(rem) << ( S - SN )
    const int64_t add = (int64_t(1) << s) >> 1;
    m_decPars = QuantPars(s, mul, add, m_decTCoeffBD);
  }

  //----- quantization -----
  {
    // 1/qstep = 2^( -BInc ) / 2^( ( QP' - 4 ) / 6 )                  // QP' = QP + 6 * ( B - 8 ) ; BInc = bit depth increase for transform coefficients
    //         = 2^( -BInc ) / 2^( ( 6 * per + rem - 4 ) / 6 )        // QP' = 6 * per + rem    [ rem in [0;5] ]
    //         = 2^( 6 - per - BInc ) / 2^( ( rem + 32 ) / 6 )        // QTAB(rem) = [ 2^( ( rem + 32 ) / 6 ) ]
    //         = 2^( 6 - per - BInc ) / QTAB(rem)
    //         = ( 1 / QTAB(rem) ) / 2^( BInc + per - 6 )
    //         = [ 2^PS / QTAB(rem) ] >> 2^( PS - 6 + per + BInc )
#if 1 // VTM
    const int ps = 20;
#else
    const int ps = 64 - m_encTCoeffBD + (6 - 1);
#endif
    const int sn = (ps - 6) + qpPer - (m_nomTCoeffBD - m_encTCoeffBD);
    const int s = std::max<int>(0, sn);
    const int64_t mul = (((int64_t(1) << ps) + (qpTab >> 1)) / qpTab) << (s - sn);
    const int64_t add = int64_t(floor(double(int64_t(1) << s) * m_roundOffset + 0.5));
    m_encPars = QuantPars(s, mul, add, m_quantIdxBD);
  }

  if (m_tcq) {
    m_tcq->setQPLambda(_qp, _lambda);
  }
}


int64_t Quantizer::quant(Block &_blk, const bool _forceCbf1, const int32_t _addCbf1, const CtxStates *_ctxStates, int64_t *_deltaFracBits) {
  if (m_tcq) {
    return m_tcq->quant(_blk, _forceCbf1, _addCbf1, _ctxStates, _deltaFracBits);
  }
  int *dat = _blk.data();
  int64_t val = 0;
  for (int y = 0; y < _blk.size().h; y++, dat += _blk.stride())
    for (int x = 0; x < _blk.size().w; x++) {
      if (dat[x] < 0)
        val = -((m_encPars.add - m_encPars.mul * int64_t(dat[x])) >> m_encPars.shift);
      else
        val = ((m_encPars.add + m_encPars.mul * int64_t(dat[x])) >> m_encPars.shift);
      dat[x] = (int) std::max<int64_t>(m_encPars.min, std::min<int64_t>(m_encPars.max, val));
    }
  if (_deltaFracBits)
    *_deltaFracBits = 0;
  return 0;
}


void Quantizer::dequant(Block &_blk) {
  if (m_tcq) {
    return m_tcq->dequant(_blk);
  }
  int *dat = _blk.data();
  for (int y = 0; y < _blk.size().h; y++, dat += _blk.stride())
    for (int x = 0; x < _blk.size().w; x++) {
      const int64_t t = (m_decPars.add + m_decPars.mul * int64_t(dat[x])) >> m_decPars.shift;
      dat[x] = (int) std::max<int64_t>(m_decPars.min, std::min<int64_t>(m_decPars.max, t));
    }
}
