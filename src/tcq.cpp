
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#include "encoder.h"
#include "entropyCoding.h"
#include "quantization.h"
#include "tcq.h"


//=================================================
//=====                                       =====
//=====    general TCQ interface              =====
//=====                                       =====
//=================================================
class TCQBase {
public:
  virtual ~TCQBase() {}
  virtual void init(const EntropyCodingBase &_ec, const PicHeader &_ph, const EncControl *_encCtrl = nullptr) = 0;
  virtual void uninit() = 0;
  virtual void setQPLambda(const int _qp, const double _lambda = 0.0) = 0;
  virtual int64_t quant(int *_tcoeffs, const bool _forceCbf1, const int32_t _addCbf1, const CtxStates *_ctxStates, int64_t *_deltaFracBits) = 0;
  virtual void dequant(int *_tcoeffs) const = 0;
};


namespace TCQ2D {
  //===== template neighbors inside coefficient group =====
  struct NbInfoInCG {
    uint8_t num;
    uint8_t inPos[5];
  };


  //===== template neighbors outside coefficient group =====
  struct NbInfoOutCG {
    uint16_t maxDist;
    uint16_t num;
    uint16_t outPos[5];
  };


  //===== indication of special scan positions (start and end of coded coefficient groups) =====
  enum class ScanPosType {
    SCAN_ISCCG = 0, // inside coded coefficient group
    SCAN_SOCCG = 1, // inside coded coefficient group
    SCAN_EOCCG = 2, // inside coded coefficient group
  };


  //===== general information about a scan position =====
  struct ScanInfo {
    int scanIdx; // scan index
    int rasterPos; // raster scan index (memory location)
    int cgIdx; // coefficient group index
    int insidePos; // index inside coefficient group
    ScanPosType spt; // whether start or end of a coded coefficient group
    int sigCtxOffsetNext; // sig context offset due to diagonal location for next coefficient
    int gtxCtxOffsetNext; // gtx context offset due to diagonal location for next coefficient
    int nextInsidePos; // index inside coefficient group for next coefficient
    NbInfoInCG nextNbInfoCG; // neighbor info inside CG for next coefficient
    int nextCGRight; // coefficient group index of right coefficient group for next coefficient
    int nextCGBelow; // coefficient group index of below coefficient group for next coefficient
  };


  //=================================================
  //=====                                       =====
  //=====    general data for a certain scan    =====
  //=====                                       =====
  //=================================================
  class ScanPars {
  public:
    ScanPars();
    ~ScanPars();
    void init(const Scan &_scan);
    void uninit();

    const ScanInfo &operator[](const int _k) const { return m_scanInfo[_k]; }
    int numCoeffs() const { return (int) m_scan.blockSize().numSamples(); }
    int numCGs() const { return numCoeffs() >> m_scan.log2CGTot(); }
    int cgSize() const { return 1 << m_scan.log2CGTot(); }
    const NbInfoOutCG *nbInfoOutCG() const { return m_nbInfoOutCG; }

  private:
    Scan m_scan;
    NbInfoInCG *m_nbInfoInCG;
    NbInfoOutCG *m_nbInfoOutCG;
    ScanInfo *m_scanInfo;
  };

  ScanPars::ScanPars() : m_scan(), m_nbInfoInCG(nullptr), m_nbInfoOutCG(nullptr), m_scanInfo(nullptr) {}

  ScanPars::~ScanPars() { uninit(); }

  void ScanPars::uninit() {
    delete[] m_nbInfoInCG;
    delete[] m_nbInfoOutCG;
    delete[] m_scanInfo;
    m_scan = Scan();
    m_nbInfoInCG = nullptr;
    m_nbInfoOutCG = nullptr;
    m_scanInfo = nullptr;
  }

  void ScanPars::init(const Scan &_scan) {
    uninit();

    //===== copy scan =====
    m_scan = _scan;

    //===== get basic parameters =====
    const int w = m_scan.blockSize().w;
    const int h = m_scan.blockSize().h;
    const int numCoeff = m_scan.numCoeff();
    const int log2CGHor = m_scan.log2CGHor();
    const int log2CGVer = m_scan.log2CGVer();
    const int numCGsHor = w >> log2CGHor;
    const int numCGsVer = h >> log2CGVer;
    const int cgSize = 1 << m_scan.log2CGTot();
    const int cgMask = cgSize - 1;

    //===== init intermediate array: raster pos to scan index =====
    int *pos2id = new int[numCoeff];
    for (int scanIdx = 0; scanIdx < numCoeff; scanIdx++)
      pos2id[m_scan[scanIdx].pos] = scanIdx;

    //===== create arrays =====
    m_nbInfoInCG = new NbInfoInCG[numCoeff];
    m_nbInfoOutCG = new NbInfoOutCG[numCoeff];
    m_scanInfo = new ScanInfo[numCoeff];

    //===== initialize arrays =====
    for (int scanIdx = 0; scanIdx < numCoeff; scanIdx++) {
      const int begCG = scanIdx - (scanIdx & cgMask);
      const int endCG = begCG + cgSize;
      const ScanPos &scanPos = m_scan[scanIdx];
      const int x = scanPos.x;
      const int y = scanPos.y;
      const int r = scanPos.pos;

      //----- inside subband neighbours -----
      {
        NbInfoInCG &nbInCG = m_nbInfoInCG[scanIdx];
        int cpos[5] = {
            (x + 1 < w ? (pos2id[r + 1] < endCG ? pos2id[r + 1] - begCG : 0) : 0),
            (x + 2 < w ? (pos2id[r + 2] < endCG ? pos2id[r + 2] - begCG : 0) : 0),
            (x + 1 < w && y + 1 < h ? (pos2id[r + 1 + w] < endCG ? pos2id[r + 1 + w] - begCG : 0) : 0),
            (y + 1 < h ? (pos2id[r + w] < endCG ? pos2id[r + w] - begCG : 0) : 0),
            (y + 2 < h ? (pos2id[r + 2 * w] < endCG ? pos2id[r + 2 * w] - begCG : 0) : 0),
        };
        for (nbInCG.num = 0; true;) {
          int nk = -1;
          for (int k = 0; k < 5; k++)
            if (cpos[k] && (nk < 0 || cpos[k] < cpos[nk]))
              nk = k;
          if (nk < 0)
            break;
          nbInCG.inPos[nbInCG.num++] = uint8_t(cpos[nk]);
          cpos[nk] = 0;
        }
        for (int k = nbInCG.num; k < 5; k++)
          nbInCG.inPos[k] = 0;
      }

      //----- outside subband neighbors -----
      {
        NbInfoOutCG &nbOutCG = m_nbInfoOutCG[scanIdx];
        int cpos[5] = {
            (x + 1 < w ? (pos2id[r + 1] >= endCG ? pos2id[r + 1] : 0) : 0),
            (x + 2 < w ? (pos2id[r + 2] >= endCG ? pos2id[r + 2] : 0) : 0),
            (x + 1 < w && y + 1 < h ? (pos2id[r + 1 + w] >= endCG ? pos2id[r + 1 + w] : 0) : 0),
            (y + 1 < h ? (pos2id[r + w] >= endCG ? pos2id[r + w] : 0) : 0),
            (y + 2 < h ? (pos2id[r + 2 * w] >= endCG ? pos2id[r + 2 * w] : 0) : 0),
        };
        for (nbOutCG.num = 0; true;) {
          int nk = -1;
          for (int k = 0; k < 5; k++)
            if (cpos[k] && (nk < 0 || cpos[k] < cpos[nk]))
              nk = k;
          if (nk < 0)
            break;
          nbOutCG.outPos[nbOutCG.num++] = uint16_t(cpos[nk]);
          cpos[nk] = 0;
        }
        for (int k = nbOutCG.num; k < 5; k++)
          nbOutCG.outPos[k] = 0;
        nbOutCG.maxDist = (scanIdx ? m_nbInfoOutCG[scanIdx - 1].maxDist : 0);
        for (int k = 0; k < nbOutCG.num; k++)
          if (nbOutCG.outPos[k] > nbOutCG.maxDist)
            nbOutCG.maxDist = nbOutCG.outPos[k];
      }

      //----- scan info -----
      {
        ScanInfo &scanInfo = m_scanInfo[scanIdx];
        scanInfo.scanIdx = scanIdx;
        scanInfo.rasterPos = r;
        scanInfo.cgIdx = numCGsHor * (y >> log2CGVer) + (x >> log2CGHor);
        scanInfo.insidePos = scanIdx & cgMask;
        scanInfo.spt = ScanPosType::SCAN_ISCCG;
        if (scanInfo.insidePos == cgMask && scanIdx > cgSize && scanIdx < numCoeff - 1)
          scanInfo.spt = ScanPosType::SCAN_SOCCG;
        else if (scanInfo.insidePos == 0 && scanIdx > 0 && scanIdx < numCoeff - cgSize)
          scanInfo.spt = ScanPosType::SCAN_EOCCG;
        if (scanIdx) {
          const int nextScanIdx = scanIdx - 1;
          const ScanPos &nextScanPos = m_scan[nextScanIdx];
          const int diag = nextScanPos.x + nextScanPos.y;
          scanInfo.sigCtxOffsetNext = (diag < 2 ? 8 : diag < 5 ? 4 : 0);
          scanInfo.gtxCtxOffsetNext = (diag < 1 ? 16 : diag < 3 ? 11 : diag < 10 ? 6 : 1);
          scanInfo.nextInsidePos = nextScanIdx & cgMask;
          scanInfo.nextNbInfoCG = m_nbInfoInCG[nextScanIdx];
          if (scanInfo.insidePos == 0) {
            const int nextCGposX = nextScanPos.x >> log2CGHor;
            const int nextCGposY = nextScanPos.y >> log2CGVer;
            const int nextCGpos = nextCGposY * numCGsHor + nextCGposX;
            scanInfo.nextCGRight = (nextCGposX < numCGsHor - 1 ? nextCGpos + 1 : 0);
            scanInfo.nextCGBelow = (nextCGposY < numCGsVer - 1 ? nextCGpos + numCGsHor : 0);
          }
        }
      }
    }

    //===== make outside data relative =====
    for (int scanIdx = 0; scanIdx < numCoeff; scanIdx++) {
      const int begCG = scanIdx - (scanIdx & cgMask);
      NbInfoOutCG &nbOutCG = m_nbInfoOutCG[scanIdx];
      for (int k = 0; k < nbOutCG.num; k++)
        nbOutCG.outPos[k] -= uint16_t(begCG);
      nbOutCG.maxDist -= uint16_t(scanIdx);
    }

    //===== delete temporary array =====
    delete[] pos2id;
  }


  //=================================================
  //=====                                       =====
  //=====    R A T E   E S T I M A T O R        =====
  //=====                                       =====
  //=================================================
  class RateEstimator {
  public:
    RateEstimator();
    ~RateEstimator();

    void init(const Scan &_scan, const Ctx &_ctx);
    void uninit();
    void initCtx(const int32_t _addCbf1 = 0, const CtxStates *_ctxStates = nullptr);

    __inline int32_t lastBits(const int _scanIdx) const {
      const ScanPos &sp = (*m_scan)[_scanIdx];
      return m_fracBitsLastX[sp.x] + m_fracBitsLastY[sp.y];
    }
    __inline const int32_t *const *sigCGBits() const { return m_fracBitsSigCG; }
    __inline const int32_t *const *sigBits(const int _state) const {
      const int setId = ((_state & 1) ? 1 + ((_state & 3) >> 1) : 0);
      return m_fracBitsSig[setId];
    }
    __inline const int32_t *const *gtxParBits() const { return m_fracBitsGtxPar; }

    int getMemSize(const Size &_blkSize) const;
    int getMemSize() const { return m_memorySize; }
    const int32_t *getRateData() const { return m_memory; }
    void setRateData(const int32_t *_data);

  private:
    void xSetFracBitsLastXY(const Ctx &_ctx, const CtxSet &_ctxSet, const int _dim, int32_t *_des, const int32_t _add = 0);
    void xSetFracBitsLastXY(const CtxStates &_ctxStates, const CtxSet &_ctxSet, const int _dim, int32_t *_des, const int32_t _add = 0);
    void xSetFracBitsLast(const Ctx &_ctx, const int32_t _addCbf1 = 0);
    void xSetFracBitsLast(const CtxStates &_ctxStates, const int32_t _addCbf1 = 0);
    void xSetFracBitsCG(const Ctx &_ctx);
    void xSetFracBitsCG(const CtxStates &_ctxStates);
    void xSetFracBitsSig(const Ctx &_ctx);
    void xSetFracBitsSig(const CtxStates &_ctxStates);
    void xSetFracBitsGtx(const Ctx &_ctx);
    void xSetFracBitsGtx(const CtxStates &_ctxStates);

  private:
    static const int sm_maxNumSigCGCtx = 2;
    static const int sm_numCtxSetsSig = 3;
    static const int sm_maxNumSigCtx = 12;
    static const int sm_maxNumGtxCtx = 21;

  private:
    std::vector<int> m_lastGroups;
    const Scan *m_scan;
    const Ctx *m_ctx;
    int m_memorySize;
    int32_t *m_memory;
    int32_t *m_fracBitsLastX;
    int32_t *m_fracBitsLastY;
    int32_t *m_fracBitsSigCG[sm_maxNumSigCGCtx];
    int32_t *m_fracBitsSig[sm_numCtxSetsSig][sm_maxNumSigCtx];
    int32_t *m_fracBitsGtxPar[sm_maxNumGtxCtx];
  };

  RateEstimator::RateEstimator() :
      m_lastGroups(), m_scan(nullptr), m_ctx(nullptr), m_memorySize(0), m_memory(nullptr), m_fracBitsLastX(nullptr),
      m_fracBitsLastY(nullptr), m_fracBitsSigCG{nullptr}, m_fracBitsSig{{nullptr}}, m_fracBitsGtxPar{nullptr} {}

  RateEstimator::~RateEstimator() { delete[] m_memory; }

  void RateEstimator::init(const Scan &_scan, const Ctx &_ctx) {
    uninit();
    {
      // copied from entropy coding base
      const size_t maxDim = std::max<size_t>(_scan.blockSize().w, _scan.blockSize().h);
      for (int k = 0; m_lastGroups.size() < maxDim; k++)
        m_lastGroups.insert(m_lastGroups.end(), size_t(1) << std::max<int>(0, (k >> 1) - 1), k);
    }
    m_scan = &_scan;
    m_ctx = &_ctx;
    m_memorySize = getMemSize(m_scan->blockSize());
    m_memory = new int32_t[m_memorySize];
    int32_t *next = m_memory;
    m_fracBitsLastX = next;
    next += m_scan->blockSize().w;
    m_fracBitsLastY = next;
    next += m_scan->blockSize().h;
    for (int k = 0; k < sm_maxNumSigCGCtx; k++) {
      m_fracBitsSigCG[k] = next;
      next += 2;
    }
    for (int s = 0; s < sm_numCtxSetsSig; s++)
      for (int k = 0; k < sm_maxNumSigCtx; k++) {
        m_fracBitsSig[s][k] = next;
        next += 2;
      }
    for (int k = 0; k < sm_maxNumGtxCtx; k++) {
      m_fracBitsGtxPar[k] = next;
      next += 6;
    }
    if (m_memory + m_memorySize != next) {
      ERROR("Something wrong in array assignement");
    }
  }

  void RateEstimator::uninit() {
    delete[] m_memory;
    m_lastGroups.clear();
    m_scan = nullptr;
    m_ctx = nullptr;
    m_memorySize = 0;
    m_memory = nullptr;
    m_fracBitsLastX = nullptr;
    m_fracBitsLastY = nullptr;
    for (int k = 0; k < sm_maxNumSigCGCtx; k++)
      m_fracBitsSigCG[k] = nullptr;
    for (int s = 0; s < sm_numCtxSetsSig; s++)
      for (int k = 0; k < sm_maxNumSigCtx; k++)
        m_fracBitsSig[s][k] = nullptr;
    for (int k = 0; k < sm_maxNumGtxCtx; k++)
      m_fracBitsGtxPar[k] = nullptr;
  }

  void RateEstimator::initCtx(const int32_t _addCbf1, const CtxStates *_ctxStates) {
    if (_ctxStates) {
      xSetFracBitsLast(*_ctxStates, _addCbf1);
      xSetFracBitsCG(*_ctxStates);
      xSetFracBitsSig(*_ctxStates);
      xSetFracBitsGtx(*_ctxStates);
    } else {
      xSetFracBitsLast(*m_ctx, _addCbf1);
      xSetFracBitsCG(*m_ctx);
      xSetFracBitsSig(*m_ctx);
      xSetFracBitsGtx(*m_ctx);
    }
  }

  int RateEstimator::getMemSize(const Size &_blkSize) const {
    int memSize = 0;
    memSize += _blkSize.w; // last X
    memSize += _blkSize.h; // last Y
    memSize += sm_maxNumSigCGCtx * 2; // sig CG
    memSize += sm_numCtxSetsSig * sm_maxNumSigCtx * 2; // sig flag
    memSize += sm_maxNumGtxCtx * 6; // gt1, par, gtx, sign
    return memSize;
  }

  void RateEstimator::setRateData(const int32_t *_data) { ::memcpy(m_memory, _data, size_t(m_memorySize) * sizeof(int32_t)); }

  void RateEstimator::xSetFracBitsLastXY(const Ctx &_ctx, const CtxSet &_ctxSet, const int _dim, int32_t *_des, const int32_t _add) {
    const int ceilLog2Dim = floor_log2(_dim - 1) + 1;
    const int clipLog2Dim = std::min<int>(ceilLog2Dim, (int) EntropyCodingBase::lastPrefixCtx.size() - 1);
    const int lastOffset = EntropyCodingBase::lastPrefixCtx[clipLog2Dim];
    const int lastShift = (clipLog2Dim + 1) >> 2;
    const int maxGroupId = m_lastGroups[_dim - 1];

    std::vector<int32_t> groupBits(maxGroupId + 1, 0);
    int32_t sumPrevBits = _add;
    for (int grId = 0; grId < maxGroupId; grId++) {
      const uint16_t id = uint16_t(lastOffset + (std::min<int>(8, grId) >> lastShift));
      const BinFracBits fb = _ctx[_ctxSet(id)].getFracBits();
      groupBits[grId] = fb[0] + sumPrevBits + (grId > 3 ? ((grId - 2) >> 1) << SCALE_BITS : 0);
      sumPrevBits += fb[1];
    }
    groupBits[maxGroupId] = sumPrevBits + (maxGroupId > 3 ? ((maxGroupId - 2) >> 1) << SCALE_BITS : 0);

    for (int k = 0; k < _dim; k++)
      *_des++ = groupBits[m_lastGroups[k]];
  }

  void RateEstimator::xSetFracBitsLastXY(const CtxStates &_ctxStates, const CtxSet &_ctxSet, const int _dim, int32_t *_des, const int32_t _add) {
    const int ceilLog2Dim = floor_log2(_dim - 1) + 1;
    const int clipLog2Dim = std::min<int>(ceilLog2Dim, (int) EntropyCodingBase::lastPrefixCtx.size() - 1);
    const int lastOffset = EntropyCodingBase::lastPrefixCtx[clipLog2Dim];
    const int lastShift = (clipLog2Dim + 1) >> 2;
    const int maxGroupId = m_lastGroups[_dim - 1];

    std::vector<int32_t> groupBits(maxGroupId + 1, 0);
    int32_t sumPrevBits = _add;
    for (int grId = 0; grId < maxGroupId; grId++) {
      const uint16_t id = uint16_t(lastOffset + (std::min<int>(8, grId) >> lastShift));
      const BinFracBits fb = _ctxStates.fracBits(_ctxSet(id));
      groupBits[grId] = fb[0] + sumPrevBits + (grId > 3 ? ((grId - 2) >> 1) << SCALE_BITS : 0);
      sumPrevBits += fb[1];
    }
    groupBits[maxGroupId] = sumPrevBits + (maxGroupId > 3 ? ((maxGroupId - 2) >> 1) << SCALE_BITS : 0);

    for (int k = 0; k < _dim; k++)
      *_des++ = groupBits[m_lastGroups[k]];
  }

  void RateEstimator::xSetFracBitsLast(const Ctx &_ctx, const int32_t _addCbf1) {
    const BinFracBits fbCbf = _ctx[Ctx::Cbf()].getFracBits();
    const int32_t cbfDelta = fbCbf[1] - fbCbf[0] + _addCbf1;
    xSetFracBitsLastXY(_ctx, Ctx::LastX, m_scan->blockSize().w, m_fracBitsLastX, cbfDelta);
    xSetFracBitsLastXY(_ctx, Ctx::LastY, m_scan->blockSize().h, m_fracBitsLastY);
  }

  void RateEstimator::xSetFracBitsLast(const CtxStates &_ctxStates, const int32_t _addCbf1) {
    const BinFracBits fbCbf = _ctxStates.fracBits(CtxStates::Cbf());
    const int32_t cbfDelta = fbCbf[1] - fbCbf[0] + _addCbf1;
    xSetFracBitsLastXY(_ctxStates, CtxStates::LastX, m_scan->blockSize().w, m_fracBitsLastX, cbfDelta);
    xSetFracBitsLastXY(_ctxStates, CtxStates::LastY, m_scan->blockSize().h, m_fracBitsLastY);
  }

  void RateEstimator::xSetFracBitsCG(const Ctx &_ctx) {
    int32_t *next = m_fracBitsSigCG[0];
    const CtxSet &ctxSet = Ctx::CoeffGroupCbf;
    for (int k = 0; k < sm_maxNumSigCGCtx; k++) {
      BinFracBits fb = _ctx[ctxSet(uint16_t(k))].getFracBits();
      *next++ = fb[0];
      *next++ = fb[1];
    }
  }

  void RateEstimator::xSetFracBitsCG(const CtxStates &_ctxStates) {
    int32_t *next = m_fracBitsSigCG[0];
    const CtxSet &ctxSet = CtxStates::CoeffGroupCbf;
    for (int k = 0; k < sm_maxNumSigCGCtx; k++) {
      BinFracBits fb = _ctxStates.fracBits(ctxSet(uint16_t(k)));
      *next++ = fb[0];
      *next++ = fb[1];
    }
  }

  void RateEstimator::xSetFracBitsSig(const Ctx &_ctx) {
    int32_t *next = m_fracBitsSig[0][0];
    for (int s = 0; s < sm_numCtxSetsSig; s++) {
      const CtxSet &ctxSet = Ctx::SigFlag[s];
      for (int k = 0; k < sm_maxNumSigCtx; k++) {
        BinFracBits fb = _ctx[ctxSet(uint16_t(k))].getFracBits();
        *next++ = fb[0];
        *next++ = fb[1];
      }
    }
  }

  void RateEstimator::xSetFracBitsSig(const CtxStates &_ctxStates) {
    int32_t *next = m_fracBitsSig[0][0];
    for (int s = 0; s < sm_numCtxSetsSig; s++) {
      const CtxSet &ctxSet = CtxStates::SigFlag[s];
      for (int k = 0; k < sm_maxNumSigCtx; k++) {
        BinFracBits fb = _ctxStates.fracBits(ctxSet(uint16_t(k)));
        *next++ = fb[0];
        *next++ = fb[1];
      }
    }
  }

  void RateEstimator::xSetFracBitsGtx(const Ctx &_ctx) {
    const CtxSet &ctxSetGt1 = Ctx::Gt1Flag;
    const CtxSet &ctxSetPar = Ctx::ParFlag;
    const CtxSet &ctxSetGt3 = Ctx::Gt3Flag;
    const int32_t sign = (1 << SCALE_BITS);
    int32_t *next = m_fracBitsGtxPar[0];
    for (int k = 0; k < sm_maxNumGtxCtx; k++) {
      BinFracBits fbGt1 = _ctx[ctxSetGt1(uint16_t(k))].getFracBits();
      BinFracBits fbPar = _ctx[ctxSetPar(uint16_t(k))].getFracBits();
      BinFracBits fbGt3 = _ctx[ctxSetGt3(uint16_t(k))].getFracBits();
      const int32_t spar0 = sign + fbPar[0];
      const int32_t spar1 = sign + fbPar[1];
      *next++ = 0;
      *next++ = fbGt1[0] + sign;
      *next++ = fbGt1[1] + spar0 + fbGt3[0];
      *next++ = fbGt1[1] + spar1 + fbGt3[0];
      *next++ = fbGt1[1] + spar0 + fbGt3[1];
      *next++ = fbGt1[1] + spar1 + fbGt3[1];
    }
  }

  void RateEstimator::xSetFracBitsGtx(const CtxStates &_ctxStates) {
    const CtxSet &ctxSetGt1 = CtxStates::Gt1Flag;
    const CtxSet &ctxSetPar = CtxStates::ParFlag;
    const CtxSet &ctxSetGt3 = CtxStates::Gt3Flag;
    const int32_t sign = (1 << SCALE_BITS);
    int32_t *next = m_fracBitsGtxPar[0];
    for (int k = 0; k < sm_maxNumGtxCtx; k++) {
      BinFracBits fbGt1 = _ctxStates.fracBits(ctxSetGt1(uint16_t(k)));
      BinFracBits fbPar = _ctxStates.fracBits(ctxSetPar(uint16_t(k)));
      BinFracBits fbGt3 = _ctxStates.fracBits(ctxSetGt3(uint16_t(k)));
      const int32_t spar0 = sign + fbPar[0];
      const int32_t spar1 = sign + fbPar[1];
      *next++ = 0;
      *next++ = fbGt1[0] + sign;
      *next++ = fbGt1[1] + spar0 + fbGt3[0];
      *next++ = fbGt1[1] + spar1 + fbGt3[0];
      *next++ = fbGt1[1] + spar0 + fbGt3[1];
      *next++ = fbGt1[1] + spar1 + fbGt3[1];
    }
  }


  //=================================================
  //=====                                       =====
  //=====    P R E - Q U A N T I Z E R          =====
  //=====                                       =====
  //=================================================
  struct PQData {
    int absLevel;
    int64_t deltaDist;
  };


  class Quantizer {
  public:
    Quantizer();

    void init(const Scan &_scan, const PicHeader &_ph, const EncControl *_encCtrl = nullptr);
    void uninit();

    void setQPLambda(const int _qp, const double _lambda = 0.0);
    void preQuantAbsTCQ(PQData *_pqData, const int _absCoeff) const;
    void preQuantAbsSQ(PQData *_pqData, const int _absCoeff) const;
    void dequantBlock(int *_tcoeffs) const;
    int getLastThreshold() const { return m_lastCoeffThres; }

  private:
    //----- general -----
    const Scan *m_scan;
    bool m_useTCQ;
    int m_numCoeff;
    int m_bitDepth;
    int m_nomTCoeffBD;
    int m_encTCoeffBD;
    int m_decTCoeffBD;
    int m_quantIdxBD;
    int64_t m_minRecTCoeff;
    int64_t m_maxRecTCoeff;
    int64_t m_stateTransTab;
    int64_t m_minAbsQIdx;
    int64_t m_maxAbsQIdx;

    //----- dequantization -----
    int m_deqShift;
    int64_t m_deqMul;
    int64_t m_deqAdd;

    //----- pre-quantization -----
    int m_qShift;
    int64_t m_qMul;
    int64_t m_qAdd;

    //----- distortion calculation -----
    int m_distShift;
    int64_t m_distAdd;
    int64_t m_distQIdxScale;
    int64_t m_distQOrgScale;

    //----- fast coefficient skipping -----
    int m_lastCoeffThres;
  };


  Quantizer::Quantizer() :
      m_scan(nullptr), m_useTCQ(false), m_numCoeff(0), m_bitDepth(0), m_nomTCoeffBD(0), m_encTCoeffBD(0), m_decTCoeffBD(0), m_quantIdxBD(0), m_minRecTCoeff(0), m_maxRecTCoeff(0), m_stateTransTab(0),
      m_minAbsQIdx(0), m_maxAbsQIdx(0), m_deqShift(0), m_deqMul(0), m_deqAdd(0), m_qShift(0), m_qMul(0), m_qAdd(0), m_distShift(0), m_distAdd(0), m_distQIdxScale(0), m_distQOrgScale(0),
      m_lastCoeffThres(0) {}


  void Quantizer::init(const Scan &_scan, const PicHeader &_ph, const EncControl *_encCtrl) {
    uninit();

    //----- intermediate -----
    int transDim = (int) _ph.blkSize().numSamples();
    int transGain = (floor_log2(transDim - 1) >> 1) + 1; // = ceil( 0.5 * log2( N ) ) for N > 1
    int residualBD = _ph.bitDepth() + 1; // +1 due to prediction (unsigned -> signed)

    //----- general -----
    m_scan = &_scan;
    m_useTCQ = (_ph.quantMethod() > 0);
    m_numCoeff = (int) m_scan->blockSize().numSamples();
    m_bitDepth = _ph.bitDepth();
    m_nomTCoeffBD = residualBD + transGain;
    m_decTCoeffBD = _ph.trCoeffBitDepth();
    m_encTCoeffBD = (_encCtrl && _encCtrl->trCoeffBitDepthEnc ? _encCtrl->trCoeffBitDepthEnc : m_decTCoeffBD);
    m_quantIdxBD = _ph.qIdxBitDepth();
    m_minRecTCoeff = -((int64_t(1) << m_decTCoeffBD) >> 1);
    m_maxRecTCoeff = -m_minRecTCoeff - 1;
    m_stateTransTab = EntropyCodingBase::stateTransTabs[_ph.quantMethod()];
    m_minAbsQIdx = int64_t(1); // 0 is considered in different path
    m_maxAbsQIdx = ((int64_t(1) << _ph.qIdxBitDepth()) >> 1) - 1;

    //----- qp related stuff -----
    setQPLambda(_ph.qp(), _encCtrl ? _encCtrl->lambda : 0.0);
  }


  void Quantizer::uninit() { *this = Quantizer(); }


  void Quantizer::setQPLambda(const int _qp, const double _lambda) {
    const int large = (1 << 10); // sufficiently large value
    const int quantQP = _qp + 6 * (m_bitDepth - 8) - (m_useTCQ ? 5 : 0);
    const int qpPer = (quantQP + 6 * large) / 6 - large;
    const int64_t qpTab = ::Quantizer::m_qtab[quantQP - 6 * qpPer];

    //----- dequantization (see ::Quantizer) ------
    {
      const int sn = 6 - qpPer - (m_decTCoeffBD - m_nomTCoeffBD);
      m_deqShift = std::max<int>(0, sn);
      m_deqMul = qpTab << (m_deqShift - sn);
      m_deqAdd = (int64_t(1) << m_deqShift) >> 1;
    }

    if (_lambda > 0.0) {
      //----- pre-quantization (see ::Quantizer) -----
      const int ps = 64 - m_encTCoeffBD + (6 - 1); // ps = 20 in VVC/HEVC/AVC
      const int sn = (ps - 6) + qpPer - (m_nomTCoeffBD - m_encTCoeffBD);
      m_qShift = std::max<int>(0, sn);
      m_qMul = (((int64_t(1) << ps) + (qpTab >> 1)) / qpTab) << (m_qShift - sn);
      m_qAdd = (int64_t(1) << m_qShift) >> 1;

      //----- distortion calculation (scaled) -----
      const double qstep = double(qpTab) * exp2(-double(6 - qpPer - (m_encTCoeffBD - m_nomTCoeffBD)));
      const double genScale = qstep / _lambda * exp2(double(SCALE_BITS - 2 * (m_encTCoeffBD - m_nomTCoeffBD)));
      const double qidxScale = genScale * qstep;
      const double qorgScale = genScale * 2.0;
      m_distShift = 62 - (m_encTCoeffBD - 1) - (m_quantIdxBD - 1) - (int) ceil(log2(qorgScale));
      m_distAdd = (int64_t(1) << m_distShift) >> 1;
      m_distQIdxScale = (int64_t) floor(exp2((double) m_distShift) * qidxScale + 0.5);
      m_distQOrgScale = (int64_t) floor(exp2((double) m_distShift) * qorgScale + 0.5);

      //----- fast coefficient skipping -----
      m_lastCoeffThres = int((int64_t(m_useTCQ ? 2 : 1) << m_qShift) / (2 * m_qMul)); // basically half of quantization step size for last
    }
  }


  void Quantizer::preQuantAbsTCQ(PQData *_pqData, const int _absCoeff) const {
    const int64_t absOrg = _absCoeff;
    const int64_t optQIdx = (m_qMul * absOrg + m_qAdd) >> m_qShift;
    int qidx = (int) std::max<int64_t>(m_minAbsQIdx, std::min<int64_t>(m_maxAbsQIdx - 3, optQIdx - 2));
    int64_t distScale = qidx * m_distQIdxScale - absOrg * m_distQOrgScale;
    PQData &pq_a = _pqData[qidx & 3];
    pq_a.deltaDist = (distScale * qidx + m_distAdd) >> m_distShift;
    pq_a.absLevel = (++qidx) >> 1;
    distScale += m_distQIdxScale;
    PQData &pq_b = _pqData[qidx & 3];
    pq_b.deltaDist = (distScale * qidx + m_distAdd) >> m_distShift;
    pq_b.absLevel = (++qidx) >> 1;
    distScale += m_distQIdxScale;
    PQData &pq_c = _pqData[qidx & 3];
    pq_c.deltaDist = (distScale * qidx + m_distAdd) >> m_distShift;
    pq_c.absLevel = (++qidx) >> 1;
    distScale += m_distQIdxScale;
    PQData &pq_d = _pqData[qidx & 3];
    pq_d.deltaDist = (distScale * qidx + m_distAdd) >> m_distShift;
    pq_d.absLevel = (++qidx) >> 1;
  }


  void Quantizer::preQuantAbsSQ(PQData *_pqData, const int _absCoeff) const {
    const int64_t absOrg = _absCoeff;
    const int64_t optQIdx = (m_qMul * absOrg + m_qAdd) >> m_qShift;
    int qidx = (int) std::max<int64_t>(m_minAbsQIdx, std::min<int64_t>(m_maxAbsQIdx - 1, optQIdx - 1));
    int64_t distScale = qidx * m_distQIdxScale - absOrg * m_distQOrgScale;
    PQData &pq_a = _pqData[0];
    pq_a.deltaDist = (distScale * qidx + m_distAdd) >> m_distShift;
    pq_a.absLevel = qidx++;
    distScale += m_distQIdxScale;
    PQData &pq_b = _pqData[1];
    pq_b.deltaDist = (distScale * qidx + m_distAdd) >> m_distShift;
    pq_b.absLevel = qidx++;
  }


  void Quantizer::dequantBlock(int *_tcoeffs) const {
    if (m_stateTransTab) {
      int scanIdx = m_numCoeff - 1;
      for (; scanIdx >= 0 && !_tcoeffs[(*m_scan)[scanIdx].pos]; scanIdx--)
        ;
      for (int state = 0; scanIdx >= 0; scanIdx--) {
        int &d = _tcoeffs[(*m_scan)[scanIdx].pos];
        if (d) {
          const int p = (d & 1);
          const int64_t q = int64_t((d << 1) + (d > 0 ? -(state & 1) : (state & 1)));
          const int64_t t = (m_deqAdd + m_deqMul * q) >> m_deqShift;
          d = (int) std::max<int64_t>(m_minRecTCoeff, std::min<int64_t>(m_maxRecTCoeff, t));
          state = int((m_stateTransTab >> ((state << 3) + (p << 2))) & 15);
        } else
          state = int((m_stateTransTab >> (state << 3)) & 15);
      }
      return;
    }
    for (int k = 0; k < m_numCoeff; k++)
      if (_tcoeffs[k]) {
        const int64_t t = (m_deqAdd + m_deqMul * int64_t(_tcoeffs[k])) >> m_deqShift;
        _tcoeffs[k] = (int) std::max<int64_t>(m_minRecTCoeff, std::min<int64_t>(m_maxRecTCoeff, t));
      }
  }


  //=================================================
  //=====                                       =====
  //=====   S T A T E  +  C G - C O N T E X T   =====
  //=====                                       =====
  //=================================================
  class State;


  struct CGCtx {
    uint8_t *cgFlags;
    uint8_t *levels;
  };


  class CommonCtx {
  public:
    CommonCtx();
    ~CommonCtx();

    void init(const ScanPars &_scanPars);
    void uninit();

    void swap() { std::swap(m_currCGCtx, m_prevCGCtx); }
    void update(const ScanInfo &_scanInfo, const State *_prevState, State &_currState);

  private:
    const NbInfoOutCG *m_nbInfo;
    int m_numCGs;
    int m_CGSize;
    CGCtx m_allCGCtx[16];
    CGCtx *m_currCGCtx;
    CGCtx *m_prevCGCtx;
    uint8_t *m_memory;
  };

  CommonCtx::CommonCtx() : m_nbInfo(nullptr), m_numCGs(0), m_CGSize(0), m_allCGCtx{CGCtx()}, m_currCGCtx(nullptr), m_prevCGCtx(nullptr), m_memory(nullptr) {}

  CommonCtx::~CommonCtx() { delete[] m_memory; }

  void CommonCtx::init(const ScanPars &_scanPars) {
    delete[] m_memory;
    m_nbInfo = _scanPars.nbInfoOutCG();
    m_numCGs = _scanPars.numCGs();
    m_CGSize = _scanPars.cgSize();
    const int chunkSize = m_numCGs + _scanPars.numCoeffs();
    m_memory = new uint8_t[16 * chunkSize];
    uint8_t *next = m_memory;
    for (int k = 0; k < 16; k++, next += chunkSize) {
      m_allCGCtx[k].cgFlags = next;
      m_allCGCtx[k].levels = next + m_numCGs;
    }
    m_currCGCtx = m_allCGCtx;
    m_prevCGCtx = m_allCGCtx + 8;
  }

  void CommonCtx::uninit() {
    delete[] m_memory;
    *this = CommonCtx();
  }

  const int g_maxRiceLen = 32;
  const int32_t g_goRiceBits[4][g_maxRiceLen] = {
      {32768,  65536,  98304,  131072, 163840, 196608, 262144, 262144, 327680, 327680, 327680, 327680, 393216, 393216, 393216, 393216,
       393216, 393216, 393216, 393216, 458752, 458752, 458752, 458752, 458752, 458752, 458752, 458752, 458752, 458752, 458752, 458752},
      {65536,  65536,  98304,  98304,  131072, 131072, 163840, 163840, 196608, 196608, 229376, 229376, 294912, 294912, 294912, 294912,
       360448, 360448, 360448, 360448, 360448, 360448, 360448, 360448, 425984, 425984, 425984, 425984, 425984, 425984, 425984, 425984},
      {98304,  98304,  98304,  98304,  131072, 131072, 131072, 131072, 163840, 163840, 163840, 163840, 196608, 196608, 196608, 196608,
       229376, 229376, 229376, 229376, 262144, 262144, 262144, 262144, 327680, 327680, 327680, 327680, 327680, 327680, 327680, 327680},
      {131072, 131072, 131072, 131072, 131072, 131072, 131072, 131072, 163840, 163840, 163840, 163840, 163840, 163840, 163840, 163840,
       196608, 196608, 196608, 196608, 196608, 196608, 196608, 196608, 229376, 229376, 229376, 229376, 229376, 229376, 229376, 229376},
  };


  struct Decision {
    int64_t rdCost;
    int64_t dist;
    int absLevel;
    int prevId;
  };


  class State {
    friend class CommonCtx;

  public:
    State(const RateEstimator &_rateEst, CommonCtx &_cctx, const int8_t _state_id);

    void init();
    void checkRdCosts(const ScanPosType _spt, const PQData &_pqDataA, const PQData &_pqDataB, Decision &_decisionA, Decision &_decisionB) const;
    void checkRdCostStart(const int32_t _lastOffset, const PQData &_pqData, Decision &_decision) const;
    void checkRdCostSkipCG(Decision &_decision, const int _skipOffset) const;
    void updateState(const ScanInfo &_scanInfo, const State *_prevStates, const Decision &_decision);
    void updateStateEOS(const ScanInfo &_scanInfo, const State *_prevStates, const State *_skipStates, const Decision &_decision, const int _skipOffset);

  private:
    int64_t m_rdCost;
    int64_t m_dist;
    int m_remRegBins;
    uint16_t m_absLevelsAndCtxInit[24]; // 16x8bit for abs levels + 16x16bit for ctx init id
    int8_t m_numSigCG;
    int8_t m_refCGCtxId;
    int8_t m_goRicePar;
    int8_t m_goRiceZero;
    const int8_t m_stateId;
    const int32_t *const *m_cgFracBitsArray;
    const int32_t *const *m_sigFracBitsArray;
    const int32_t *const *m_gtxFracBitsArray;
    const int32_t *m_fracBitsCG;
    const int32_t *m_fracBitsSig;
    const int32_t *m_fracBitsGtx;
    const RateEstimator &m_rateEst;
    CommonCtx &m_commonCtx;
  };


  State::State(const RateEstimator &_rateEst, CommonCtx &_cctx, const int8_t _stateId) :
      m_rdCost(0), m_dist(0), m_remRegBins(0), m_absLevelsAndCtxInit{0}, m_numSigCG(0), m_refCGCtxId(0), m_goRicePar(0), m_goRiceZero(0), m_stateId(_stateId), m_cgFracBitsArray(nullptr),
      m_sigFracBitsArray(nullptr), m_gtxFracBitsArray(nullptr), m_fracBitsCG(nullptr), m_fracBitsSig(nullptr), m_fracBitsGtx(nullptr), m_rateEst(_rateEst), m_commonCtx(_cctx) {}


  void State::init() {
    m_rdCost = std::numeric_limits<int64_t>::max() >> 1;
    m_dist = 0;
    m_remRegBins = 4; // just large enough for last scan pos
    m_numSigCG = 0;
    m_refCGCtxId = -1;
    m_goRicePar = 0;
    m_goRiceZero = 0;
    m_cgFracBitsArray = m_rateEst.sigCGBits();
    m_sigFracBitsArray = m_rateEst.sigBits(m_stateId);
    m_gtxFracBitsArray = m_rateEst.gtxParBits();
    m_fracBitsCG = m_cgFracBitsArray[0];
    m_fracBitsSig = m_sigFracBitsArray[0];
    m_fracBitsGtx = m_gtxFracBitsArray[0];
  }


  void State::checkRdCosts(const ScanPosType _spt, const PQData &_pqDataA, const PQData &_pqDataB, Decision &_decisionA, Decision &_decisionB) const {
    const int32_t *goRiceTab = g_goRiceBits[m_goRicePar];
    int64_t rdCostA = m_rdCost + _pqDataA.deltaDist;
    int64_t rdCostB = m_rdCost + _pqDataB.deltaDist;
    int64_t rdCostZ = m_rdCost;
    if (m_remRegBins >= 4) {
      if (_pqDataA.absLevel < 4)
        rdCostA += m_fracBitsGtx[_pqDataA.absLevel];
      else {
        const int value = (_pqDataA.absLevel - 4) >> 1;
        rdCostA += m_fracBitsGtx[_pqDataA.absLevel - (value << 1)] + goRiceTab[value < g_maxRiceLen ? value : g_maxRiceLen - 1];
      }
      if (_pqDataB.absLevel < 4)
        rdCostB += m_fracBitsGtx[_pqDataB.absLevel];
      else {
        const int value = (_pqDataB.absLevel - 4) >> 1;
        rdCostB += m_fracBitsGtx[_pqDataB.absLevel - (value << 1)] + goRiceTab[value < g_maxRiceLen ? value : g_maxRiceLen - 1];
      }
      if (_spt == ScanPosType::SCAN_ISCCG) {
        rdCostA += m_fracBitsSig[1];
        rdCostB += m_fracBitsSig[1];
        rdCostZ += m_fracBitsSig[0];
      } else if (_spt == ScanPosType::SCAN_SOCCG) {
        rdCostA += m_fracBitsCG[1] + m_fracBitsSig[1];
        rdCostB += m_fracBitsCG[1] + m_fracBitsSig[1];
        rdCostZ += m_fracBitsCG[1] + m_fracBitsSig[0];
      } else if (m_numSigCG) {
        rdCostA += m_fracBitsSig[1];
        rdCostB += m_fracBitsSig[1];
        rdCostZ += m_fracBitsSig[0];
      } else
        rdCostZ = _decisionA.rdCost;
    } else {
      rdCostA += (1 << SCALE_BITS) + goRiceTab[_pqDataA.absLevel <= m_goRiceZero ? _pqDataA.absLevel - 1 : (_pqDataA.absLevel < g_maxRiceLen ? _pqDataA.absLevel : g_maxRiceLen - 1)];
      rdCostB += (1 << SCALE_BITS) + goRiceTab[_pqDataB.absLevel <= m_goRiceZero ? _pqDataB.absLevel - 1 : (_pqDataB.absLevel < g_maxRiceLen ? _pqDataB.absLevel : g_maxRiceLen - 1)];
      rdCostZ += goRiceTab[m_goRiceZero];
    }
    if (rdCostA < _decisionA.rdCost) {
      _decisionA.rdCost = rdCostA;
      _decisionA.dist = m_dist + _pqDataA.deltaDist;
      _decisionA.absLevel = _pqDataA.absLevel;
      _decisionA.prevId = m_stateId;
    }
    if (rdCostZ < _decisionA.rdCost) {
      _decisionA.rdCost = rdCostZ;
      _decisionA.dist = m_dist;
      _decisionA.absLevel = 0;
      _decisionA.prevId = m_stateId;
    }
    if (rdCostB < _decisionB.rdCost) {
      _decisionB.rdCost = rdCostB;
      _decisionB.dist = m_dist + _pqDataB.deltaDist;
      _decisionB.absLevel = _pqDataB.absLevel;
      _decisionB.prevId = m_stateId;
    }
  }


  void State::checkRdCostStart(const int32_t _lastOffset, const PQData &_pqData, Decision &_decision) const {
    int64_t rdCost = _pqData.deltaDist + _lastOffset;
    if (_pqData.absLevel < 4)
      rdCost += m_fracBitsGtx[_pqData.absLevel];
    else {
      const int value = (_pqData.absLevel - 4) >> 1;
      rdCost += m_fracBitsGtx[_pqData.absLevel - (value << 1)] + g_goRiceBits[m_goRicePar][value < g_maxRiceLen ? value : g_maxRiceLen - 1];
    }
    if (rdCost < _decision.rdCost) {
      _decision.rdCost = rdCost;
      _decision.dist = _pqData.deltaDist;
      _decision.absLevel = _pqData.absLevel;
      _decision.prevId = -1;
    }
  }


  void State::checkRdCostSkipCG(Decision &_decision, const int _skipOffset) const {
    int64_t rdCost = m_rdCost + m_fracBitsCG[0];
    if (rdCost < _decision.rdCost) {
      _decision.rdCost = rdCost;
      _decision.dist = m_dist;
      _decision.absLevel = 0;
      _decision.prevId = _skipOffset + m_stateId;
    }
  }


  void State::updateState(const ScanInfo &_scanInfo, const State *_prevStates, const Decision &_decision) {
    m_rdCost = _decision.rdCost;
    m_dist = _decision.dist;
    if (_decision.prevId > -2) {
      if (_decision.prevId >= 0) {
        const State *prevState = _prevStates + _decision.prevId;
        m_numSigCG = prevState->m_numSigCG + !!_decision.absLevel;
        m_refCGCtxId = prevState->m_refCGCtxId;
        m_fracBitsCG = prevState->m_fracBitsCG;
        m_remRegBins = prevState->m_remRegBins - 1;
        m_goRicePar = prevState->m_goRicePar;
        if (m_remRegBins >= 4) {
          m_remRegBins -= (_decision.absLevel < 2 ? _decision.absLevel : 3);
        }
        ::memcpy(m_absLevelsAndCtxInit, prevState->m_absLevelsAndCtxInit, sizeof(m_absLevelsAndCtxInit));
      } else {
        m_numSigCG = 1;
        m_refCGCtxId = -1;
        ::memset(m_absLevelsAndCtxInit, 0, sizeof(m_absLevelsAndCtxInit));
      }
      uint8_t *levels = reinterpret_cast<uint8_t *>(m_absLevelsAndCtxInit);
      levels[_scanInfo.insidePos] = (uint8_t) std::min<int>(255, _decision.absLevel);
      if (m_remRegBins >= 4) {
        int tinit = m_absLevelsAndCtxInit[8 + _scanInfo.nextInsidePos];
        int sumAbs = tinit >> 8;
        int sumAbs1 = (tinit >> 3) & 31;
        int sumNum = tinit & 7;
        const NbInfoInCG &nbInfo = _scanInfo.nextNbInfoCG;
        for (int k = 0; k < nbInfo.num; k++) {
          const int t = levels[nbInfo.inPos[k]];
          sumAbs += t;
          sumAbs1 += std::min<int>(4 + (t & 1), t);
          sumNum += !!t;
        }
        const int sigCtx = std::min((sumAbs1 + 1) >> 1, 3);
        const int gtxCtx = std::min(sumAbs1 - sumNum, 4);
        const int riceCtx = std::max(std::min(31, sumAbs - 20), 0);
        m_fracBitsSig = m_sigFracBitsArray[_scanInfo.sigCtxOffsetNext + sigCtx];
        m_fracBitsGtx = m_gtxFracBitsArray[_scanInfo.gtxCtxOffsetNext + gtxCtx];
        m_goRicePar = (int8_t) EntropyCodingBase::riceParsTable[riceCtx];
      } else {
        int sumAbs = m_absLevelsAndCtxInit[8 + _scanInfo.nextInsidePos] >> 8;
        const NbInfoInCG &nbInfo = _scanInfo.nextNbInfoCG;
        for (int k = 0; k < nbInfo.num; k++)
          sumAbs += levels[nbInfo.inPos[k]];
        const int riceCtx = std::min(31, sumAbs);
        m_goRicePar = (int8_t) EntropyCodingBase::riceParsTable[riceCtx];
        m_goRiceZero = (1 + (m_stateId & 1)) << m_goRicePar;
      }
    }
  }


  void State::updateStateEOS(const ScanInfo &_scanInfo, const State *_prevStates, const State *_skipStates, const Decision &_decision, const int _skipOffset) {
    m_rdCost = _decision.rdCost;
    m_dist = _decision.dist;
    if (_decision.prevId > -2) {
      const State *prevState = nullptr;
      if (_decision.prevId >= _skipOffset) {
        prevState = _skipStates + (_decision.prevId - _skipOffset);
        m_numSigCG = 0;
        ::memset(m_absLevelsAndCtxInit, 0, 16 * sizeof(uint8_t));
      } else if (_decision.prevId >= 0) {
        prevState = _prevStates + _decision.prevId;
        m_numSigCG = prevState->m_numSigCG + !!_decision.absLevel;
        ::memcpy(m_absLevelsAndCtxInit, prevState->m_absLevelsAndCtxInit, 16 * sizeof(uint8_t));
      } else {
        m_numSigCG = 1;
        ::memset(m_absLevelsAndCtxInit, 0, 16 * sizeof(uint8_t));
      }

      reinterpret_cast<uint8_t *>(m_absLevelsAndCtxInit)[_scanInfo.insidePos] = (uint8_t) std::min<int>(255, _decision.absLevel);
      m_commonCtx.update(_scanInfo, prevState, *this);

      const int tinit = m_absLevelsAndCtxInit[8 + _scanInfo.nextInsidePos];
      const int sumNum = tinit & 7;
      const int sumAbs1 = (tinit >> 3) & 31;
      const int sumAbs = tinit >> 8;
      const int sigCtx = std::min((sumAbs1 + 1) >> 1, 3);
      const int gtxCtx = std::min(sumAbs1 - sumNum, 4);
      const int riceCtx = std::max(std::min(31, sumAbs - 20), 0);
      m_fracBitsSig = m_sigFracBitsArray[_scanInfo.sigCtxOffsetNext + sigCtx];
      m_fracBitsGtx = m_gtxFracBitsArray[_scanInfo.gtxCtxOffsetNext + gtxCtx];
      m_goRicePar = (int8_t) EntropyCodingBase::riceParsTable[riceCtx];
      m_goRiceZero = (1 + (m_stateId & 1)) << m_goRicePar;
    }
  }


  void CommonCtx::update(const ScanInfo &_scanInfo, const State *_prevState, State &_currState) {
    uint8_t *cgFlags = m_currCGCtx[_currState.m_stateId].cgFlags;
    uint8_t *levels = m_currCGCtx[_currState.m_stateId].levels;
    size_t cpSize = m_nbInfo[_scanInfo.scanIdx - 1].maxDist * sizeof(uint8_t);
    if (_prevState && _prevState->m_refCGCtxId >= 0) {
      ::memcpy(cgFlags, m_prevCGCtx[_prevState->m_refCGCtxId].cgFlags, m_numCGs * sizeof(uint8_t));
      ::memcpy(levels + _scanInfo.scanIdx, m_prevCGCtx[_prevState->m_refCGCtxId].levels + _scanInfo.scanIdx, cpSize);
    } else {
      ::memset(cgFlags, 0, m_numCGs * sizeof(uint8_t));
      ::memset(levels + _scanInfo.scanIdx, 0, cpSize);
    }
    cgFlags[_scanInfo.cgIdx] = !!_currState.m_numSigCG;
    ::memcpy(levels + _scanInfo.scanIdx, _currState.m_absLevelsAndCtxInit, m_CGSize * sizeof(uint8_t));

    const bool sigCGRight = (_scanInfo.nextCGRight ? cgFlags[_scanInfo.nextCGRight] : false);
    const bool sigCGBelow = (_scanInfo.nextCGBelow ? cgFlags[_scanInfo.nextCGBelow] : false);
    const int sigCGCtx = (sigCGRight || sigCGBelow ? 1 : 0);
    _currState.m_numSigCG = 0;
    _currState.m_goRicePar = 0;
    _currState.m_goRiceZero = 0;
    _currState.m_refCGCtxId = _currState.m_stateId;
    _currState.m_fracBitsCG = _currState.m_cgFracBitsArray[sigCGCtx];

    uint16_t tmplInit[16] = {0};
    const int scanBeg = _scanInfo.scanIdx - m_CGSize;
    const NbInfoOutCG *nbOut = m_nbInfo + scanBeg;
    const uint8_t *absLevels = levels + scanBeg;
    for (int id = 0; id < m_CGSize; id++, nbOut++) {
      int sumAbs = 0, sumAbs1 = 0, sumNum = 0;
      for (int k = 0; k < nbOut->num; k++) {
        const int t = absLevels[nbOut->outPos[k]];
        sumAbs += t;
        sumAbs1 += std::min<int>(4 + (t & 1), t);
        sumNum += !!t;
      }
      tmplInit[id] = uint16_t(sumNum) + (uint16_t(sumAbs1) << 3) + ((uint16_t) std::min<int>(127, sumAbs) << 8);
    }
    ::memset(_currState.m_absLevelsAndCtxInit, 0, 16 * sizeof(uint8_t));
    ::memcpy(_currState.m_absLevelsAndCtxInit + 8, tmplInit, 16 * sizeof(uint16_t));
  }


  //=================================================
  //=====                                       =====
  //=====   M A I N    T C Q                    =====
  //=====                                       =====
  //=================================================
#define DI(l, p)                                                                                                                                                                                       \
  { std::numeric_limits<int64_t>::max() >> 2, 0, l, p }
#define DX                                                                                                                                                                                             \
  { std::numeric_limits<int64_t>::max() >> 2, 0, 0, 0 }
  static const Decision s_startDec[3][16] = {{
                                                 DI(-1, -2),
                                                 DI(0, 1),
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                             },
                                             {
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(0, 4),
                                                 DI(0, 5),
                                                 DI(0, 6),
                                                 DI(0, 7),
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                                 DX,
                                             },
                                             {
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(-1, -2),
                                                 DI(0, 8),
                                                 DI(0, 9),
                                                 DI(0, 10),
                                                 DI(0, 11),
                                                 DI(0, 12),
                                                 DI(0, 13),
                                                 DI(0, 14),
                                                 DI(0, 15),
                                             }};
#undef DX
#undef DI
  static const int s_numStates[3] = {1, 4, 8};


  class TCQ : public TCQBase {
  public:
    TCQ();
    ~TCQ();

    void init(const EntropyCodingBase &_ec, const PicHeader &_ph, const EncControl *_encCtrl = nullptr);
    void uninit();
    void setQPLambda(const int _qp, const double _lambda = 0.0);
    int64_t quant(int *_tcoeffs, const bool _forceCbf1, const int32_t _addCbf1, const CtxStates *_ctxStates, int64_t *_deltaFracBits);
    void dequant(int *_tcoeffs) const;

  private:
    template<int qm>
    void xDecide(const ScanPosType _spt, const int _absCoeff, const int _lastOffset, Decision *_decisions);
    template<int qm>
    void xUpdate(const ScanInfo &_si, const int _absCoeff);

  private:
    int m_quantMethod;
    int m_numCoeffs;
    Quantizer m_quant;
    RateEstimator m_rateEst;
    ScanPars m_scanPars;
    CommonCtx m_commonCtx;
    State m_allStates[24];
    State *m_currStates;
    State *m_prevStates;
    State *m_skipStates;
    State m_startState;
    Decision *m_trellis;
  };


#define SI(x)                                                                                                                                                                                          \
  { m_rateEst, m_commonCtx, x }
  TCQ::TCQ() :
      m_quantMethod(0), m_numCoeffs(0), m_quant(), m_rateEst(), m_scanPars(), m_commonCtx(), m_allStates{SI(0), SI(1), SI(2), SI(3), SI(4), SI(5), SI(6), SI(7), SI(0), SI(1), SI(2), SI(3),
                                                                                                         SI(4), SI(5), SI(6), SI(7), SI(0), SI(1), SI(2), SI(3), SI(4), SI(5), SI(6), SI(7)},
      m_currStates(m_allStates), m_prevStates(m_currStates + 8), m_skipStates(m_prevStates + 8), m_startState SI(0), m_trellis(nullptr) {}
#undef SI


  TCQ::~TCQ() { delete[] m_trellis; }


  void TCQ::init(const EntropyCodingBase &_ec, const PicHeader &_ph, const EncControl *_encCtrl) {
    m_quantMethod = _ph.quantMethod();
    m_numCoeffs = (int) _ph.blkSize().numSamples();
    m_quant.init(_ec.getScan(), _ph, _encCtrl);
    m_rateEst.init(_ec.getScan(), _ec.getCtx());
    m_scanPars.init(_ec.getScan());
    m_commonCtx.init(m_scanPars);
    delete[] m_trellis;
    m_trellis = new Decision[_ph.blkSize().numSamples() * 16];
  }


  void TCQ::uninit() {
    m_quantMethod = 0;
    m_numCoeffs = 0;
    m_commonCtx.uninit();
    m_scanPars.uninit();
    m_rateEst.uninit();
    m_quant.uninit();
    delete[] m_trellis;
    m_trellis = nullptr;
  }


  void TCQ::setQPLambda(const int _qp, const double _lambda) { m_quant.setQPLambda(_qp, _lambda); }

  int64_t TCQ::quant(int *_tcoeffs, const bool _forceCbf1, const int32_t _addCbf1, const CtxStates *_ctxStates, int64_t *_deltaFracBits) {
    //----- speed-up: skip unlikely last positions -----
    const int numStates = s_numStates[m_quantMethod];
    const int absThres = m_quant.getLastThreshold();
    int firstScanIdx = m_numCoeffs - 1;
    for (; firstScanIdx >= 0; firstScanIdx--)
      if (abs(_tcoeffs[m_scanPars[firstScanIdx].rasterPos]) > absThres)
        break;
    if (firstScanIdx < 0) {
      if (_forceCbf1) {
        firstScanIdx = std::min<int>(2, m_numCoeffs - 1);
      } else {
        ::memset(_tcoeffs, 0, m_numCoeffs * sizeof(int));
        return 0;
      }
    }

    //----- initialize rates and states -----
    m_rateEst.initCtx(_addCbf1, _ctxStates);
    for (int k = 0; k < numStates; k++) {
      m_allStates[k].init();
      m_allStates[k + 8].init();
      m_allStates[k + 16].init();
    }
    m_startState.init();

    //----- populate trellis -----
    if (m_quantMethod > 1)
      for (int scanIdx = firstScanIdx; scanIdx >= 0; scanIdx--) {
        const ScanInfo &scanInfo = m_scanPars[scanIdx];
        xUpdate<2>(m_scanPars[scanIdx], abs(_tcoeffs[scanInfo.rasterPos]));
      }
    else if (m_quantMethod > 0)
      for (int scanIdx = firstScanIdx; scanIdx >= 0; scanIdx--) {
        const ScanInfo &scanInfo = m_scanPars[scanIdx];
        xUpdate<1>(m_scanPars[scanIdx], abs(_tcoeffs[scanInfo.rasterPos]));
      }
    else
      for (int scanIdx = firstScanIdx; scanIdx >= 0; scanIdx--) {
        const ScanInfo &scanInfo = m_scanPars[scanIdx];
        xUpdate<0>(m_scanPars[scanIdx], abs(_tcoeffs[scanInfo.rasterPos]));
      }

    //----- find best path -----
    Decision decision = {std::numeric_limits<int64_t>::max(), 0, -1, -2};
    int64_t minPathCost = (_forceCbf1 ? std::numeric_limits<int64_t>::max() : 0);
    int64_t minPathDist = 0;
    bool cbf = false;
    for (int state = 0; state < numStates; state++)
      if (m_trellis[state].rdCost < minPathCost) {
        decision.prevId = state;
        minPathCost = m_trellis[state].rdCost;
        minPathDist = m_trellis[state].dist;
        cbf = true;
      }

    //----- backward scanning -----
    const Decision *trellisStage = m_trellis;
    int scanIdx = 0;
    for (; decision.prevId >= 0; scanIdx++, trellisStage += (numStates << 1)) {
      decision = trellisStage[decision.prevId];
      int &tcoeff = _tcoeffs[m_scanPars[scanIdx].rasterPos];
      tcoeff = (tcoeff < 0 ? -decision.absLevel : decision.absLevel);
    }
    for (; scanIdx < m_numCoeffs; scanIdx++)
      _tcoeffs[m_scanPars[scanIdx].rasterPos] = 0;

    if (_deltaFracBits) {
      *_deltaFracBits = minPathCost - minPathDist;
      if (cbf && _addCbf1 > 0)
        *_deltaFracBits -= _addCbf1;
    }
    return minPathCost;
  }


  void TCQ::dequant(int *_tcoeffs) const { m_quant.dequantBlock(_tcoeffs); }


  template<int qm>
  void TCQ::xDecide(const ScanPosType _spt, const int _absCoeff, const int _lastOffset, Decision *_decisions) {
    //----- clear decisions -----
    const int numStates = s_numStates[qm];
    ::memcpy(_decisions, s_startDec[qm], (numStates << 1) * sizeof(Decision));

    //------ pre-quantization -----
    PQData pqData[4];
    if constexpr (qm > 0)
      m_quant.preQuantAbsTCQ(pqData, _absCoeff);
    else
      m_quant.preQuantAbsSQ(pqData, _absCoeff);

    //----- trellis decision -----
    if constexpr (qm > 1) {
      // TCQ with 8 states
      m_prevStates[0].checkRdCosts(_spt, pqData[0], pqData[2], _decisions[0], _decisions[2]);
      m_prevStates[1].checkRdCosts(_spt, pqData[3], pqData[1], _decisions[5], _decisions[7]);
      m_prevStates[2].checkRdCosts(_spt, pqData[0], pqData[2], _decisions[1], _decisions[3]);
      m_prevStates[3].checkRdCosts(_spt, pqData[3], pqData[1], _decisions[6], _decisions[4]);
      m_prevStates[4].checkRdCosts(_spt, pqData[0], pqData[2], _decisions[2], _decisions[0]);
      m_prevStates[5].checkRdCosts(_spt, pqData[3], pqData[1], _decisions[4], _decisions[6]);
      m_prevStates[6].checkRdCosts(_spt, pqData[0], pqData[2], _decisions[3], _decisions[1]);
      m_prevStates[7].checkRdCosts(_spt, pqData[3], pqData[1], _decisions[7], _decisions[5]);
    } else if constexpr (qm > 0) {
      // TCQ with 4 states
      m_prevStates[0].checkRdCosts(_spt, pqData[0], pqData[2], _decisions[0], _decisions[1]);
      m_prevStates[1].checkRdCosts(_spt, pqData[3], pqData[1], _decisions[2], _decisions[3]);
      m_prevStates[2].checkRdCosts(_spt, pqData[0], pqData[2], _decisions[1], _decisions[0]);
      m_prevStates[3].checkRdCosts(_spt, pqData[3], pqData[1], _decisions[3], _decisions[2]);
    } else {
      // scalar quantization
      m_prevStates[0].checkRdCosts(_spt, pqData[0], pqData[1], _decisions[0], _decisions[0]);
    }
    if (_spt == ScanPosType::SCAN_EOCCG) {
      for (int k = 0; k < numStates; k++)
        m_skipStates[k].checkRdCostSkipCG(_decisions[k], numStates);
    }
    if constexpr (qm > 1) {
      m_startState.checkRdCostStart(_lastOffset, pqData[0], _decisions[0]);
      m_startState.checkRdCostStart(_lastOffset, pqData[2], _decisions[2]);
    } else if constexpr (qm > 0) {
      m_startState.checkRdCostStart(_lastOffset, pqData[0], _decisions[0]);
      m_startState.checkRdCostStart(_lastOffset, pqData[2], _decisions[1]);
    } else {
      m_startState.checkRdCostStart(_lastOffset, pqData[0], _decisions[0]);
      m_startState.checkRdCostStart(_lastOffset, pqData[1], _decisions[0]);
    }
  }


  template<int qm>
  void TCQ::xUpdate(const ScanInfo &_si, const int _absCoeff) {
    const int numStates = s_numStates[qm];
    Decision *decisions = m_trellis + _si.scanIdx * (numStates << 1);

    std::swap(m_prevStates, m_currStates);
    xDecide<qm>(_si.spt, _absCoeff, m_rateEst.lastBits(_si.scanIdx), decisions);

    if (_si.scanIdx) {
      if (_si.insidePos == 0) {
        m_commonCtx.swap();
        for (int k = 0; k < numStates; k++)
          m_currStates[k].updateStateEOS(_si, m_prevStates, m_skipStates, decisions[k], numStates);
        ::memcpy(decisions + numStates, decisions, numStates * sizeof(Decision));
      } else {
        for (int k = 0; k < numStates; k++)
          m_currStates[k].updateState(_si, m_prevStates, decisions[k]);
      }
      if (_si.spt == ScanPosType::SCAN_SOCCG)
        std::swap(m_prevStates, m_skipStates);
    }
  }

} // namespace TCQ2D


//=================================================
//=====                                       =====
//=====   I N T E R F A C E                   =====
//=====                                       =====
//=================================================
TCQ::TCQ() : p(nullptr) {}

TCQ::~TCQ() { delete reinterpret_cast<TCQBase *>(p); }

void TCQ::initPicture(const EntropyCodingBase &_ec, const PicHeader &_ph, const EncControl *_encCtrl) {
  p = new TCQ2D::TCQ();
  reinterpret_cast<TCQBase *>(p)->init(_ec, _ph, _encCtrl);
}

void TCQ::uninit() {
  delete reinterpret_cast<TCQBase *>(p);
  p = nullptr;
}

void TCQ::setQPLambda(const int _qp, const double _lambda) { reinterpret_cast<TCQBase *>(p)->setQPLambda(_qp, _lambda); }

int64_t TCQ::quant(Block &_blk, const bool _forceCbf1, const int32_t _addCbf1, const CtxStates *_ctxStates, int64_t *_deltaFracBits) {
  if ((int) _blk.stride() != _blk.size().w) {
    Block blk(_blk);
    int64_t cost = reinterpret_cast<TCQBase *>(p)->quant(blk.data(), _forceCbf1, _addCbf1, _ctxStates, _deltaFracBits);
    _blk = blk;
    return cost;
  }
  return reinterpret_cast<TCQBase *>(p)->quant(_blk.data(), _forceCbf1, _addCbf1, _ctxStates, _deltaFracBits);
}

void TCQ::dequant(Block &_blk) {
  if ((int) _blk.stride() != _blk.size().w) {
    Block blk(_blk);
    reinterpret_cast<TCQBase *>(p)->dequant(blk.data());
    _blk = blk;
  }
  reinterpret_cast<TCQBase *>(p)->dequant(_blk.data());
}
