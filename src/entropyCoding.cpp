
#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>

#include "entropyCoding.h"


CtxSet::CtxSet(const uint16_t _offset, const uint16_t _size) : m_offset(_offset), m_size(_size) {}

CtxSet::CtxSet(const CtxSet &_ctxSet) : m_offset(_ctxSet.m_offset), m_size(_ctxSet.m_size) {}

CtxSet::CtxSet(std::initializer_list<CtxSet> _ctxSets) : m_offset(std::numeric_limits<uint16_t>::max()), m_size(0) {
  for (auto iter = _ctxSets.begin(); iter != _ctxSets.end(); iter++) {
    m_offset = std::min<uint16_t>(m_offset, (*iter).m_offset);
    m_size = std::max<uint16_t>(m_size, (*iter).m_offset + (*iter).m_size);
  }
  m_size -= m_offset;
}


std::vector<std::vector<uint16_t>> CtxSetCfg::sm_initTables(sm_numInitTables);


CtxSet CtxSetCfg::addCtxSet(std::initializer_list<std::initializer_list<uint8_t>> _initSets) {
  if (_initSets.size() != size_t(sm_numInitTables + 1)) {
    ERROR(_initSets.size() << " init tables specified, but " << sm_numInitTables + 1 << " init tables required.");
  }
  const std::size_t startIdx = sm_initTables[0].size();
  const std::size_t numValues = (*_initSets.begin()).size();
  auto setIter = _initSets.begin();
  // init values
  for (uint32_t setId = 0; setId < sm_numInitTables; setId++, setIter++) {
    std::vector<uint16_t> &initTable = sm_initTables[setId];
    if ((*setIter).size() != numValues) {
      ERROR("Number of init values do not match for all sets (" << (*setIter).size() << " != " << numValues << ").");
    }
    initTable.resize(startIdx + numValues);
    std::size_t elemId = startIdx;
    for (auto elemIter = (*setIter).begin(); elemIter != (*setIter).end(); elemIter++, elemId++)
      initTable[elemId] = uint16_t(*elemIter) << 8;
  }
  // window sizes
  if ((*setIter).size() != numValues) {
    ERROR("Number of init values do not match for all sets (" << (*setIter).size() << " != " << numValues << ").");
  }
  for (uint32_t setId = 0; setId < sm_numInitTables; setId++) {
    std::vector<uint16_t> &initTable = sm_initTables[setId];
    std::size_t elemId = startIdx;
    for (auto elemIter = (*setIter).begin(); elemIter != (*setIter).end(); elemIter++, elemId++)
      initTable[elemId] += uint16_t(*elemIter);
  }
  return CtxSet((uint16_t) startIdx, (uint16_t) numValues);
}


const std::vector<uint16_t> &CtxSetCfg::getInitTable(const uint32_t _initId) {
  if (_initId >= sm_numInitTables) {
    ERROR("Invalid initId (" << _initId << "), only " << sm_numInitTables << " tables defined.");
  }
  return sm_initTables[_initId];
}


#define CNU 35
const CtxSet CtxSetCfg::Cbf = CtxSetCfg::addCtxSet({
    {
        15,
        6,
        5,
        14,
    },
    {
        23,
        5,
        20,
        7,
    },
    {
        15,
        12,
        5,
        7,
    },
    {
        5,
        1,
        8,
        9,
    },
});
const CtxSet CtxSetCfg::CoeffGroupCbf = CtxSetCfg::addCtxSet({
    {
        25,
        45,
    },
    {
        25,
        30,
    },
    {
        18,
        31,
    },
    {
        8,
        5,
    },
});
const CtxSet CtxSetCfg::LastX = CtxSetCfg::addCtxSet({
    {
        6, 6, 12, 14, 6, 4, 14, 7, 6, 4, 29, 7, 6, 6, 12, 28, 7, 13, 13, 35,
    },
    {
        6, 13, 12, 6, 6, 12, 14, 14, 13, 12, 29, 7, 6, 13, 36, 28, 14, 13, 5, 26,
    },
    {
        13, 5, 4, 21, 14, 4, 6, 14, 21, 11, 14, 7, 14, 5, 11, 21, 30, 22, 13, 42,
    },
    {
        8, 5, 4, 5, 4, 4, 5, 4, 1, 0, 4, 1, 0, 0, 0, 0, 1, 0, 0, 0,
    },
});
const CtxSet CtxSetCfg::LastY = CtxSetCfg::addCtxSet({
    {
        5, 5, 20, 13, 13, 19, 21, 6, 12, 12, 14, 14, 5, 4, 12, 13, 7, 13, 12, 41,
    },
    {
        5, 5, 12, 6, 6, 4, 6, 14, 5, 12, 14, 7, 13, 5, 13, 21, 14, 20, 12, 34,
    },
    {
        13, 5, 4, 6, 13, 11, 14, 6, 5, 3, 14, 22, 6, 4, 3, 6, 22, 29, 20, 34,
    },
    {
        8, 5, 8, 5, 5, 4, 5, 5, 4, 0, 5, 4, 1, 0, 0, 1, 4, 0, 0, 0,
    },
});
const CtxSet CtxSetCfg::SigFlag[] = {
    CtxSetCfg::addCtxSet({
        {
            17,
            41,
            49,
            36,
            1,
            49,
            50,
            37,
            48,
            51,
            58,
            45,
        },
        {
            17,
            41,
            42,
            29,
            25,
            49,
            43,
            37,
            33,
            58,
            51,
            30,
        },
        {
            25,
            19,
            28,
            14,
            25,
            20,
            29,
            30,
            19,
            37,
            30,
            38,
        },
        {
            12,
            9,
            9,
            10,
            9,
            9,
            9,
            10,
            8,
            8,
            8,
            10,
        },
    }),
    CtxSetCfg::addCtxSet({
        {
            26,
            45,
            53,
            46,
            49,
            54,
            61,
            39,
            35,
            39,
            39,
            39,
        },
        {
            19,
            38,
            38,
            46,
            34,
            54,
            54,
            39,
            6,
            39,
            39,
            39,
        },
        {
            11,
            38,
            46,
            54,
            27,
            39,
            39,
            39,
            44,
            39,
            39,
            39,
        },
        {
            9,
            13,
            8,
            8,
            8,
            8,
            8,
            5,
            8,
            0,
            0,
            0,
        },
    }),
    CtxSetCfg::addCtxSet({
        {
            19,
            54,
            39,
            39,
            50,
            39,
            39,
            39,
            0,
            39,
            39,
            39,
        },
        {
            19,
            39,
            54,
            39,
            19,
            39,
            39,
            39,
            56,
            39,
            39,
            39,
        },
        {
            18,
            39,
            39,
            39,
            27,
            39,
            39,
            39,
            0,
            39,
            39,
            39,
        },
        {
            8,
            8,
            8,
            8,
            8,
            0,
            4,
            4,
            0,
            0,
            0,
            0,
        },
    }),
};
const CtxSet CtxSetCfg::Gt1Flag = CtxSetCfg::addCtxSet({
    {
        0, 0, 33, 34, 35, 21, 25, 34, 35, 28, 29, 40, 42, 43, 29, 30, 49, 36, 37, 45, 38,
    },
    {
        0, 17, 26, 19, 35, 21, 25, 34, 20, 28, 29, 33, 27, 28, 29, 22, 34, 28, 44, 37, 38,
    },
    {
        25, 25, 11, 27, 20, 21, 33, 12, 28, 21, 22, 34, 28, 29, 29, 30, 36, 29, 45, 30, 23,
    },
    {
        9, 5, 10, 13, 13, 10, 9, 10, 13, 13, 13, 9, 10, 10, 10, 13, 8, 9, 10, 10, 13,
    },
});
const CtxSet CtxSetCfg::ParFlag = CtxSetCfg::addCtxSet({
    {
        33, 40, 25, 41, 26, 42, 25, 33, 26, 34, 27, 25, 41, 42, 42, 35, 33, 27, 35, 42, 43,
    },
    {
        18, 17, 33, 18, 26, 42, 25, 33, 26, 42, 27, 25, 34, 42, 42, 35, 26, 27, 42, 20, 20,
    },
    {
        33, 25, 18, 26, 34, 27, 25, 26, 19, 42, 35, 33, 19, 27, 35, 35, 34, 42, 20, 43, 20,
    },
    {
        8, 9, 12, 13, 13, 13, 10, 13, 13, 13, 13, 13, 13, 13, 13, 13, 10, 13, 13, 13, 13,
    },
});
const CtxSet CtxSetCfg::Gt3Flag = CtxSetCfg::addCtxSet({
    {
        25, 0, 0, 17, 25, 26, 0, 9, 25, 33, 19, 0, 25, 33, 26, 20, 25, 33, 27, 35, 22,
    },
    {
        17, 0, 1, 17, 25, 18, 0, 9, 25, 33, 34, 9, 25, 18, 26, 20, 25, 18, 19, 27, 29,
    },
    {
        25, 1, 40, 25, 33, 11, 17, 25, 25, 18, 4, 17, 33, 26, 19, 13, 33, 19, 20, 28, 22,
    },
    {
        1, 5, 9, 9, 9, 6, 5, 9, 10, 10, 9, 9, 9, 9, 9, 9, 6, 8, 9, 9, 10,
    },
});
const CtxSet CtxSetCfg::PredId = CtxSetCfg::addCtxSet({
    {
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
    },
    {
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
    },
    {
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
    },
    {
        DWS,
        DWS,
        DWS,
        DWS,
        DWS,
        DWS,
        DWS,
        DWS,
    },
});
const CtxSet CtxSetCfg::TransId = CtxSetCfg::addCtxSet({
    {
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
    },
    {
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
    },
    {
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
        CNU,
    },
    {
        DWS,
        DWS,
        DWS,
        DWS,
        DWS,
        DWS,
        DWS,
        DWS,
    },
});
const uint32_t CtxSetCfg::NumberOfContexts = (uint32_t) CtxSetCfg::sm_initTables[0].size();


Ctx::Ctx() : m_pmBuffer(new ProbModel[CtxSetCfg::NumberOfContexts]) {}

Ctx::Ctx(const Ctx &_ctx) : Ctx() { *this = _ctx; }

Ctx::Ctx(Ctx &&_ctx) noexcept : m_pmBuffer(_ctx.m_pmBuffer) { _ctx.m_pmBuffer = nullptr; }

Ctx::~Ctx() { delete[] m_pmBuffer; }

void Ctx::init(const int _qp, const uint32_t _initId) {
  const std::vector<uint16_t> &initTab = CtxSetCfg::getInitTable(_initId);
  const int qp = std::max(0, std::min(_qp, 63));
  for (uint32_t k = 0; k < CtxSetCfg::NumberOfContexts; k++)
    m_pmBuffer[k].init(qp, initTab[k]);
}

Ctx &Ctx::operator=(const Ctx &_ctx) {
  ::memcpy(m_pmBuffer, _ctx.m_pmBuffer, CtxSetCfg::NumberOfContexts * sizeof(ProbModel));
  return *this;
}

Ctx &Ctx::operator=(Ctx &&_ctx) noexcept {
  delete[] m_pmBuffer;
  m_pmBuffer = _ctx.m_pmBuffer;
  _ctx.m_pmBuffer = nullptr;
  return *this;
}

SubCtx Ctx::operator=(SubCtx &&_sub) {
  ::memcpy(m_pmBuffer + _sub.m_ctxSet(), _sub.m_ctx.m_pmBuffer + _sub.m_ctxSet(), _sub.m_ctxSet.size() * sizeof(ProbModel));
  return std::move(_sub);
}

void Ctx::swap(Ctx &_ctx) { std::swap(m_pmBuffer, _ctx.m_pmBuffer); }


CtxSet CtxStates::_init(const CtxSet &_ctxSet, uint16_t &_num) {
  uint16_t size = _ctxSet.size();
  CtxSet ctxSet(_num, _ctxSet.size());
  _num += size;
  return ctxSet;
}

uint16_t ctxStatesCount = 0;
const CtxSet CtxStates::Cbf = CtxStates::_init(Ctx::Cbf, ctxStatesCount);
const CtxSet CtxStates::CoeffGroupCbf = CtxStates::_init(Ctx::CoeffGroupCbf, ctxStatesCount);
const CtxSet CtxStates::LastX = CtxStates::_init(Ctx::LastX, ctxStatesCount);
const CtxSet CtxStates::LastY = CtxStates::_init(Ctx::LastY, ctxStatesCount);
const CtxSet CtxStates::SigFlag[] = {CtxStates::_init(Ctx::SigFlag[0], ctxStatesCount), CtxStates::_init(Ctx::SigFlag[1], ctxStatesCount), CtxStates::_init(Ctx::SigFlag[2], ctxStatesCount)};
const CtxSet CtxStates::Gt1Flag = CtxStates::_init(Ctx::Gt1Flag, ctxStatesCount);
const CtxSet CtxStates::ParFlag = CtxStates::_init(Ctx::ParFlag, ctxStatesCount);
const CtxSet CtxStates::Gt3Flag = CtxStates::_init(Ctx::Gt3Flag, ctxStatesCount);
const uint16_t CtxStates::NumberOfContexts = ctxStatesCount;


CtxStates::CtxStates() : m_mem(new uint8_t[CtxStates::NumberOfContexts]), m_states(m_mem) {}

CtxStates::CtxStates(const Ctx &_ctx) : CtxStates() { initFrom(_ctx); }

CtxStates::CtxStates(const CtxStates &_ctxStates) : CtxStates() { copyFrom(_ctxStates.m_states); }

CtxStates::CtxStates(CtxStates &&_ctxStates) noexcept : m_mem(_ctxStates.m_mem), m_states(_ctxStates.m_states) { _ctxStates.m_mem = nullptr; }

CtxStates::CtxStates(uint8_t *_memory) : m_mem(nullptr), m_states(_memory) {}

CtxStates::~CtxStates() { delete[] m_mem; }

CtxStates &CtxStates::operator=(const CtxStates &_ctxStates) {
  copyFrom(_ctxStates.m_states);
  return *this;
}

CtxStates &CtxStates::operator=(CtxStates &&_ctxStates) noexcept {
  delete[] m_mem;
  m_mem = _ctxStates.m_mem;
  m_states = _ctxStates.m_states;
  _ctxStates.m_mem = nullptr;
  return *this;
}

void CtxStates::initFrom(const Ctx &_ctx) {
  _add(CtxStates::Cbf, Ctx::Cbf, _ctx);
  _add(CtxStates::CoeffGroupCbf, Ctx::CoeffGroupCbf, _ctx);
  _add(CtxStates::LastX, Ctx::LastX, _ctx);
  _add(CtxStates::LastY, Ctx::LastY, _ctx);
  _add(CtxStates::SigFlag[0], Ctx::SigFlag[0], _ctx);
  _add(CtxStates::SigFlag[1], Ctx::SigFlag[1], _ctx);
  _add(CtxStates::SigFlag[2], Ctx::SigFlag[2], _ctx);
  _add(CtxStates::Gt1Flag, Ctx::Gt1Flag, _ctx);
  _add(CtxStates::ParFlag, Ctx::ParFlag, _ctx);
  _add(CtxStates::Gt3Flag, Ctx::Gt3Flag, _ctx);
}

void CtxStates::copyFrom(const uint8_t *_mem) { ::memcpy(m_states, _mem, CtxStates::NumberOfContexts * sizeof(uint8_t)); }

void CtxStates::copyTo(uint8_t *_mem) const { ::memcpy(_mem, m_states, CtxStates::NumberOfContexts * sizeof(uint8_t)); }

void CtxStates::_add(const CtxSet &_des, const CtxSet &_src, const Ctx &_ctx) {
  if (_des.size() != _src.size()) {
    ERROR("Size of context sets is different.");
  }
  for (uint16_t k = 0; k < _des.size(); k++) {
    m_states[_des(k)] = _ctx[_src(k)].state();
  }
}


Scan::Scan() : m_blkSize(), m_log2CGSize(), m_scanPos(nullptr) {}

Scan::Scan(const Size &_blkSize) : Scan() { init(_blkSize); }

Scan::Scan(const Scan &_scan) : m_blkSize(_scan.m_blkSize), m_log2CGSize(_scan.m_log2CGSize), m_scanPos(new ScanPos[m_blkSize.numSamples()]) {
  ::memcpy(m_scanPos, _scan.m_scanPos, sizeof(ScanPos) * m_blkSize.numSamples());
}

Scan::Scan(Scan &&_scan) noexcept : m_blkSize(_scan.m_blkSize), m_log2CGSize(_scan.m_log2CGSize), m_scanPos(_scan.m_scanPos) { _scan.m_scanPos = nullptr; }

Scan::~Scan() { delete[] m_scanPos; }

Scan &Scan::operator=(const Scan &_scan) {
  delete[] m_scanPos;
  m_blkSize = _scan.m_blkSize;
  m_log2CGSize = _scan.m_log2CGSize;
  m_scanPos = new ScanPos[m_blkSize.numSamples()];
  ::memcpy(m_scanPos, _scan.m_scanPos, sizeof(ScanPos) * m_blkSize.numSamples());
  return *this;
}

Scan &Scan::operator=(Scan &&_scan) noexcept {
  m_blkSize = _scan.m_blkSize;
  m_log2CGSize = _scan.m_log2CGSize;
  std::swap(m_scanPos, _scan.m_scanPos);
  return *this;
}

std::vector<Pos> xGetDiagScan(const Size &_s) {
  std::vector<Pos> scan;
  scan.reserve(_s.numSamples());
  const int numDiag = _s.w + _s.h - 1;
  for (int d = 0; d < numDiag; d++)
    for (int k = 0; k <= d; k++) {
      Pos p(k, d - k);
      if (p < _s)
        scan.push_back(p);
    }
  return scan;
}

Scan &Scan::init(const Size &_blkSize) {
  delete m_scanPos;
  m_blkSize = _blkSize;
  m_log2CGSize = Size(2, 2); // 4x4 coefficient groups
  m_scanPos = new ScanPos[m_blkSize.numSamples()];

  std::vector<Pos> inScan = xGetDiagScan(Size(1 << m_log2CGSize.w, 1 << m_log2CGSize.h));
  std::vector<Pos> outScan = xGetDiagScan(Size(m_blkSize.w >> m_log2CGSize.w, m_blkSize.h >> m_log2CGSize.h));
  size_t scanIdx = 0;
  for (size_t outIdx = 0; outIdx < outScan.size(); outIdx++)
    for (size_t inIdx = 0; inIdx < inScan.size(); inIdx++, scanIdx++) {
      ScanPos &scanPos = m_scanPos[scanIdx];
      const Pos &out = outScan[outIdx];
      const Pos &in = inScan[inIdx];
      scanPos.y = (out.y << m_log2CGSize.h) + in.y;
      scanPos.x = (out.x << m_log2CGSize.w) + in.x;
      scanPos.d = scanPos.y + scanPos.x;
      scanPos.pos = scanPos.y * m_blkSize.w + scanPos.x;
      scanPos.numn = 0;
      if (scanPos.x + 1 < m_blkSize.w) {
        scanPos.n[scanPos.numn++] = scanPos.pos + 1;
        if (scanPos.x + 2 < m_blkSize.w)
          scanPos.n[scanPos.numn++] = scanPos.pos + 2;
      }
      if (scanPos.y + 1 < m_blkSize.h) {
        scanPos.n[scanPos.numn++] = scanPos.pos + m_blkSize.w;
        if (scanPos.x + 1 < m_blkSize.w)
          scanPos.n[scanPos.numn++] = scanPos.pos + m_blkSize.w + 1;
        if (scanPos.y + 2 < m_blkSize.h)
          scanPos.n[scanPos.numn++] = scanPos.pos + (m_blkSize.w << 1);
      }
    }
  return *this;
}


const std::vector<int> EntropyCodingBase::lastPrefixCtx = {0, 0, 0, 3, 6, 10, 15};

const std::vector<uint32_t> EntropyCodingBase::riceParsTable = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3};

const int EntropyCodingBase::state2set[] = {0, 1, 0, 2, 0, 1, 0, 2};

const uint64_t EntropyCodingBase::stateTransTabs[] = {
    UINT64_C(0), UINT64_C(587280912), UINT64_C(6274468666787591456)
    // represents the following state transition tables (curr : next[par=0]  next[par=1])
    //
    //    (0) no tcq:        0 : 0 0
    //
    //    (1) 4 states:      0 : 0 1
    //                       1 : 2 3
    //                       2 : 1 0
    //                       3 : 3 2
    //
    //    (2) 8 states:      0 : 0 2
    //                       1 : 5 7
    //                       2 : 1 3
    //                       3 : 6 4
    //                       4 : 2 0
    //                       5 : 4 6
    //                       6 : 3 1
    //                       7 : 7 5
};


EntropyCodingBase::EntropyCodingBase(const AvailableBlocks *avail) : m_stateTransTab(0), m_qidxDynRange(0), m_blkSize(), m_ctx(), m_scan(), m_lastGroups(), m_minInLastGroup(), m_avail(avail) {}

void EntropyCodingBase::init(const PicHeader &_ph) {
  const uint32_t sliceType = 2; // intra slice
  m_stateTransTab = stateTransTabs[_ph.quantMethod()];
  m_qidxDynRange = _ph.qIdxBitDepth() - 1;
  m_blkSize = _ph.blkSize();
  m_ctx.init(_ph.qp(), sliceType);
  m_scan.init(_ph.blkSize());
  m_lastGroups.clear();
  m_minInLastGroup.clear();
  const size_t maxDim = std::max<size_t>(m_blkSize.w, m_blkSize.h);
  for (int k = 0; m_lastGroups.size() < maxDim; k++) {
    m_minInLastGroup.push_back((int) m_lastGroups.size());
    m_lastGroups.insert(m_lastGroups.end(), size_t(1) << std::max<int>(0, (k >> 1) - 1), k);
  }
  // check CG size
  const Size log2CGSize = m_scan.log2CGSize();
  const int numInCG = 1 << (log2CGSize.w + log2CGSize.h);
  if (_ph.quantMethod() == 2) {
    if (numInCG < 4) {
      ERROR("For TCQ with 8 states, a coefficient group must at least contain 4 coefficients.");
    }
  } else if (_ph.quantMethod() == 1) {
    if (numInCG < 2) {
      ERROR("For TCQ with 4 states, a coefficient group must at least contain 2 coefficients.");
    }
  }
  if (numInCG > 16) {
    ERROR("For current implementation, a coefficient group must not contain more than 16 coefficients.");
  }
}

void EntropyCodingBase::uninit() {
  m_stateTransTab = 0;
  m_qidxDynRange = 0;
  m_blkSize = Size();
  m_ctx = Ctx();
  m_scan = Scan();
  m_lastGroups = std::vector<int>();
  m_minInLastGroup = std::vector<int>();
}

std::vector<int> EntropyCodingBase::getMPMs(const Pos &_pos) const {
  const int maxPId = 66;
  const int numModes = maxPId + 1;
  const int numPer45 = maxPId >> 2;
  const int numAng = (numPer45 << 2) + 1;
  const int numExtra = numModes - numAng;
  const int VER = maxPId - numPer45;
  const int DCHOR = (numExtra > 1 ? 1 : maxPId - numPer45 * 3);

  std::vector<int> mpms(3, 0);
  const int L = std::max<int>(0, m_avail->getIPredMode(_pos + Pos(-1, 0)));
  const int T = std::max<int>(0, m_avail->getIPredMode(_pos + Pos(0, -1)));
  mpms[0] = 0;
  mpms[1] = (T != mpms[0] ? T : L != mpms[0] ? L : DCHOR);
  mpms[2] = (T != mpms[0] && T != mpms[1] ? T : L != mpms[0] && L != mpms[1] ? L : DCHOR != mpms[1] ? 1 : VER);

  return mpms;
}


EntropyEncoder::EntropyEncoder(OByteStream &_os, AvailableBlocks *avail) : EntropyCodingBase(avail), m_aenc(_os), m_storedCtx(), m_countOnly(false), m_sumFracBits(0) {}

void EntropyEncoder::initPicture(const PicHeader &_ph) {
  EntropyCodingBase::init(_ph);
  m_aenc.start();
}

void EntropyEncoder::finishPicture() {
  m_aenc.finish();
  EntropyCodingBase::uninit();
}


EntropyDecoder::EntropyDecoder(IByteStream &_is, AvailableBlocks *avail) : EntropyCodingBase(avail), m_adec(_is) {}

void EntropyDecoder::initPicture(const PicHeader &_ph) {
  EntropyCodingBase::init(_ph);
  m_adec.start();
}

void EntropyDecoder::finishPicture() {
  m_adec.finish();
  EntropyCodingBase::uninit();
}


int32_t EntropyEncoder::estTrIdx(const int _trId) {
  startCounting();
  xWriteTransId(_trId);
  int64_t fb = stopCounting();
  return int32_t(fb);
}

double EntropyEncoder::estPrIdx(const Pos &_pos, const int _prId) {
  startCounting();
  xWritePredId(_pos, _prId);
  double fb = stopCounting() / (double) (2 << SCALE_BITS);
  return fb;
}

double EntropyEncoder::estBlock(const Block &_blk, const int _trId) {
  startCounting();
  if (_blk.size() != m_blkSize) {
    ERROR("Block size (" << _blk.size() << ") does not match expected block size of " << m_blkSize);
  }
  if (_blk.stride() == (size_t) _blk.size().w) {
    xWriteBlock(_blk, _trId, true);
    double fb = stopCounting() / (double) (2 << SCALE_BITS);
    return fb;
  }
  Block blkCpy(_blk);
  xWriteBlock(blkCpy, _trId, true);
  double fb = stopCounting() / (double) (2 << SCALE_BITS);
  return fb;
}


void EntropyEncoder::writeBlock(const Pos &_pos, const Block &_blk, const int _prId, const int _trId) {
  if (_blk.size() != m_blkSize) {
    ERROR("Block size (" << _blk.size() << ") does not match expected block size of " << m_blkSize);
  }
  xWritePredId(_pos, _prId);
  if (_blk.stride() == (size_t) _blk.size().w) {
    xWriteBlock(_blk, _trId, false);
    return;
  }
  Block blkCpy(_blk);
  xWriteBlock(blkCpy, _trId, false);
}

void EntropyDecoder::readBlock(const Pos &_pos, Block &_blk, int &_prId, int &_trId) {
  if (_blk.size() != m_blkSize) {
    ERROR("Block size (" << _blk.size() << ") does not match expected block size of " << m_blkSize);
  }
  _prId = xReadPredId(_pos);
  if (_blk.stride() == (size_t) _blk.size().w) {
    xReadBlock(_blk, _trId);
    return;
  }
  Block tmpBlk(_blk.size());
  xReadBlock(tmpBlk, _trId);
  _blk = tmpBlk;
}


void EntropyEncoder::xWriteBlock(const Block &_blk, const int _tidx, const bool skipTransId) { xWriteQIndexes2D(_blk.data(), _tidx, skipTransId); }

void EntropyDecoder::xReadBlock(Block &_blk, int &_tidx) { xReadQIndexes2D(_blk.data(), _tidx); }


void EntropyEncoder::xWriteQIndexes2D(const int *_qidx, const int _tidx, const bool skipTransId) {
  const int log2CGHor = m_scan.log2CGHor();
  const int log2CGVer = m_scan.log2CGVer();
  const int log2CGTot = log2CGHor + log2CGVer;
  const int cgMask = (1 << log2CGTot) - 1;
  const int numCoeff = (int) m_blkSize.numSamples();
  const int numHorCgs = m_blkSize.w >> log2CGHor;
  const int numVerCgs = m_blkSize.h >> log2CGVer;

  std::vector<std::vector<int>> cg_cbf(numVerCgs + 1, std::vector<int>(numHorCgs + 1, 0));
  int lastScanPos = -1;
  for (int k = numCoeff - 1; k >= 0; k--) {
    const ScanPos &spos = m_scan[k];
    if (_qidx[spos.pos]) {
      if (lastScanPos < 0)
        lastScanPos = k;
      cg_cbf[spos.y >> log2CGVer][spos.x >> log2CGHor] = 1;
      k = (k >> log2CGTot) << log2CGTot;
    }
  }

  if (!encBin(lastScanPos >= 0, Ctx::Cbf()))
    return;
  if (!skipTransId) {
    xWriteTransId(_tidx);
  }

  const ScanPos &lastPos = m_scan[lastScanPos];
  xWriteLastPos(lastPos.x, m_blkSize.w, Ctx::LastX);
  xWriteLastPos(lastPos.y, m_blkSize.h, Ctx::LastY);

  int state = 0;
  bool anyNonZeroInCG = true;
  for (int k = lastScanPos; k >= 0; k--) {
    const ScanPos &spos = m_scan[k];
    if ((k & cgMask) == cgMask && k < lastScanPos && k > cgMask) {
      const int cg_xpos = (spos.x >> log2CGHor);
      const int cg_ypos = (spos.y >> log2CGVer);
      const int cg_right = cg_cbf[cg_ypos][cg_xpos + 1];
      const int cg_bottom = cg_cbf[cg_ypos + 1][cg_xpos];
      const uint16_t ncgs = uint16_t(cg_right | cg_bottom);
      if (!encBin(cg_cbf[cg_ypos][cg_xpos], Ctx::CoeffGroupCbf(ncgs))) {
        k = (k >> log2CGTot) << log2CGTot;
        continue;
      }
      anyNonZeroInCG = false;
    }
    CCtx cctx(_qidx, spos, k == lastScanPos);
    bool inferSig = (k > cgMask && (k & cgMask) == 0 && !anyNonZeroInCG) || (k == lastScanPos);
    xWriteQIndex(_qidx[spos.pos], state, cctx, inferSig);
    anyNonZeroInCG = anyNonZeroInCG || (_qidx[spos.pos] != 0);
    updateState(state, _qidx[spos.pos]);
  }
}

void EntropyDecoder::xReadQIndexes2D(int *_qidx, int &_tidx) {
  const int log2CGHor = m_scan.log2CGHor();
  const int log2CGVer = m_scan.log2CGVer();
  const int log2CGTot = log2CGHor + log2CGVer;
  const int cgMask = (1 << log2CGTot) - 1;
  const int numCoeff = (int) m_blkSize.numSamples();
  const int numHorCgs = m_blkSize.w >> log2CGHor;
  const int numVerCgs = m_blkSize.h >> log2CGVer;

  std::vector<std::vector<int>> cg_cbf(numVerCgs + 1, std::vector<int>(numHorCgs + 1, 0));
  ::memset(_qidx, 0, sizeof(int) * numCoeff);
  _tidx = 0;

  if (!decBin(Ctx::Cbf()))
    return;

  _tidx = xReadTransId();

  int lastScanPos = -1;
  int lastX = xReadLastPos(m_blkSize.w, Ctx::LastX);
  int lastY = xReadLastPos(m_blkSize.h, Ctx::LastY);
  for (int k = numCoeff - 1; lastScanPos < 0; k--) {
    const ScanPos &spos = m_scan[k];
    if (spos.x == lastX && spos.y == lastY)
      lastScanPos = k;
  }
  const ScanPos &sposLast = m_scan[lastScanPos];
  cg_cbf[sposLast.y >> log2CGVer][sposLast.x >> log2CGHor] = 1;

  int state = 0;
  bool anyNonZeroInCG = true;
  for (int k = lastScanPos; k >= 0; k--) {
    const ScanPos &spos = m_scan[k];
    if ((k & cgMask) == cgMask && k < lastScanPos && k > cgMask) {
      const int cg_xpos = (spos.x >> log2CGHor);
      const int cg_ypos = (spos.y >> log2CGVer);
      const int cg_right = cg_cbf[cg_ypos][cg_xpos + 1];
      const int cg_bottom = cg_cbf[cg_ypos + 1][cg_xpos];
      const uint16_t ncgs = uint16_t(cg_right | cg_bottom);
      cg_cbf[cg_ypos][cg_xpos] = decBin(Ctx::CoeffGroupCbf(ncgs));
      if (!cg_cbf[cg_ypos][cg_xpos]) {
        k = (k >> log2CGTot) << log2CGTot;
        continue;
      }
      anyNonZeroInCG = false;
    }
    CCtx cctx(_qidx, spos, k == lastScanPos);
    bool inferSig = (k > cgMask && (k & cgMask) == 0 && !anyNonZeroInCG) || (k == lastScanPos);
    _qidx[spos.pos] = xReadQIndex(state, cctx, inferSig);
    anyNonZeroInCG = anyNonZeroInCG || (_qidx[spos.pos] != 0);
    updateState(state, _qidx[spos.pos]);
  }
}


void EntropyEncoder::xWritePredId(const Pos &_pos, const int _prId) {
  std::vector<int> mpms = getMPMs(_pos);
  if (encBin(_prId == mpms[0], Ctx::PredId(0u)))
    return;
  if (encBin(_prId == mpms[1], Ctx::PredId(1u)))
    return;
  if (encBin(_prId == mpms[2], Ctx::PredId(2u)))
    return;
  int precMPS = 0;
  for (int mpm: mpms)
    if (_prId > mpm)
      precMPS++;
  const int remVal = _prId - precMPS;
  encBinsEP(remVal, 6);
}

std::vector<int> sortMPMS(const std::vector<int> &org_mpms) {
  std::vector<int> sorted = org_mpms;
  std::sort(sorted.begin(), sorted.end());
  return sorted;
}

int EntropyDecoder::xReadPredId(const Pos &_pos) {
  std::vector<int> mpms = getMPMs(_pos);
  if (decBin(Ctx::PredId(0u)))
    return mpms[0];
  if (decBin(Ctx::PredId(1u)))
    return mpms[1];
  if (decBin(Ctx::PredId(2u)))
    return mpms[2];
  int pid = decBinsEP(6);
  std::vector<int> sortedMPMS = sortMPMS(mpms);
  for (int mpm: sortedMPMS)
    if (pid >= mpm)
      pid++;
  return pid;
}


void EntropyEncoder::xWriteTransId(const int _trId) {
  for (int binId = 0; binId < 4; binId++)
    if (encBin(_trId == binId, Ctx::TransId((uint16_t) std::min(7, binId))))
      break;
}

int EntropyDecoder::xReadTransId() {
  for (int binId = 0; binId < 4; binId++)
    if (decBin(Ctx::TransId((uint16_t) std::min(7, binId))))
      return binId;
  return 4;
}


void EntropyEncoder::xWriteLastPos(const int _val, const int _dim, const CtxSet &_ctxSet) {
  const int ceilLog2Dim = floor_log2(_dim - 1) + 1;
  const int clipLog2Dim = std::min<int>(ceilLog2Dim, (int) lastPrefixCtx.size() - 1);
  const int lastOffset = lastPrefixCtx[clipLog2Dim];
  const int lastShift = (clipLog2Dim + 1) >> 2;
  const int maxGroupId = m_lastGroups[_dim - 1];
  const int groupId = m_lastGroups[_val];

  for (int binId = 0; binId < groupId; binId++)
    encBin(true, _ctxSet(uint16_t(lastOffset + (std::min<int>(8, binId) >> lastShift))));
  if (groupId < maxGroupId)
    encBin(false, _ctxSet(uint16_t(lastOffset + (std::min<int>(8, groupId) >> lastShift))));

  if (groupId > 3) {
    const int rem = _val - m_minInLastGroup[groupId];
    for (int k = ((groupId - 2) >> 1) - 1; k >= 0; k--)
      encBinEP((rem >> k) & 1);
  }
}

int EntropyDecoder::xReadLastPos(const int _dim, const CtxSet &_ctxSet) {
  const int ceilLog2Dim = floor_log2(_dim - 1) + 1;
  const int clipLog2Dim = std::min<int>(ceilLog2Dim, (int) lastPrefixCtx.size() - 1);
  const int lastOffset = lastPrefixCtx[clipLog2Dim];
  const int lastShift = (clipLog2Dim + 1) >> 2;
  const int maxGroupId = m_lastGroups[_dim - 1];

  int groupId = maxGroupId;
  for (int binId = 0; binId < maxGroupId; binId++)
    if (!decBin(_ctxSet(uint16_t(lastOffset + (std::min<int>(8, binId) >> lastShift))))) {
      groupId = binId;
      break;
    }

  int value = m_minInLastGroup[groupId];
  if (groupId > 3) {
    for (int k = ((groupId - 2) >> 1) - 1; k >= 0; k--)
      value += decBinEP() << k;
  }
  return value;
}


void EntropyEncoder::xWriteQIndex(const int _qidx, const int _state, const CCtx &_cctx, const bool _inferSig) {
  const int sset = state2set[_state];
  const uint32_t ricePar = riceParsTable[std::max<int>(0, std::min<int>(31, _cctx.sumAbs - 20))];
  const uint32_t abs_val = uint32_t(_qidx < 0 ? -_qidx : _qidx);
  if (_inferSig || encBin(abs_val > 0, Ctx::SigFlag[sset](_cctx.ctxSig))) {
    if (encBin(abs_val > 1, Ctx::Gt1Flag(_cctx.ctxGtx))) {
      encBin(abs_val & 1, Ctx::ParFlag(_cctx.ctxGtx));
      if (encBin(abs_val > 3, Ctx::Gt3Flag(_cctx.ctxGtx)))
        xEncRiceEG0((abs_val - 4) >> 1, ricePar);
    }
    encBinEP(_qidx < 0);
  }
}

void EntropyEncoder::xWriteQBypass(const int _qidx, const int _state, const CCtx &_cctx) {
  const uint32_t ricePar = riceParsTable[std::min<int>(31, _cctx.sumAbs)];
  const int posZero = (_state < 2 ? 1 : 2) << ricePar;
  const int abs_val = (_qidx < 0 ? -_qidx : _qidx);
  const int rem = (!abs_val ? posZero : abs_val <= posZero ? abs_val - 1 : abs_val);
  xEncRiceEG0(uint32_t(rem), ricePar);
  if (abs_val)
    encBinEP(_qidx < 0);
}


int EntropyDecoder::xReadQIndex(const int _state, const CCtx &_cctx, const bool _inferSig) {
  const int sset = state2set[_state];
  const uint32_t ricePar = riceParsTable[std::max<int>(0, std::min<int>(31, _cctx.sumAbs - 20))];
  ;
  int val = 0;
  if (_inferSig || decBin(Ctx::SigFlag[sset](_cctx.ctxSig))) {
    val++;
    if (decBin(Ctx::Gt1Flag(_cctx.ctxGtx))) {
      val++;
      if (decBin(Ctx::ParFlag(_cctx.ctxGtx)))
        val++;
      if (decBin(Ctx::Gt3Flag(_cctx.ctxGtx)))
        val += (1 + (int) xDecRiceEG0(ricePar)) << 1;
    }
    if (decBinEP())
      val = -val;
  }
  return val;
}

int EntropyDecoder::xReadQBypass(const int _state, const CCtx &_cctx) {
  const uint32_t ricePar = riceParsTable[std::min<int>(31, _cctx.sumAbs)];
  const int posZero = (_state < 2 ? 1 : 2) << ricePar;
  const int rem = (int) xDecRiceEG0(ricePar);
  int val = (rem == posZero ? 0 : rem < posZero ? rem + 1 : rem);
  if (val && decBinEP())
    val = -val;
  return val;
}


void EntropyEncoder::xEncRiceEG0(const uint32_t _val, const uint32_t _ricePar) {
  const uint32_t valThres = riceCutoff << _ricePar;
  if (_val < valThres) {
    const uint32_t mask = (1u << _ricePar) - 1u;
    const uint32_t nump = (_val >> _ricePar) + 1u;
    const uint32_t pval = (1u << nump) - 2u;
    const uint32_t sval = (_val & mask);
    encBinsEP(pval, nump);
    encBinsEP(sval, _ricePar);
    return;
  }
  const uint32_t maxNump = 32u - riceCutoff - m_qidxDynRange;
  uint32_t nump = 0;
  uint32_t cval = (_val >> _ricePar) - riceCutoff;
  uint32_t nums = 0;
  if (cval >= ((1u << maxNump) - 1u)) {
    nump = maxNump;
    nums = m_qidxDynRange;
  } else {
    while (cval > ((2u << nump) - 2u))
      nump++;
    nums = nump + _ricePar + 1u;
  }
  const uint32_t totNump = nump + riceCutoff;
  const uint32_t mask = (1u << _ricePar) - 1u;
  const uint32_t pval = (1u << totNump) - 1u;
  const uint32_t delta = cval - ((1u << nump) - 1u);
  const uint32_t sval = (delta << _ricePar) | (_val & mask);
  encBinsEP(pval, totNump);
  encBinsEP(sval, nums);
}


uint32_t EntropyDecoder::xDecRiceEG0(const uint32_t _ricePar) {
  const uint32_t maxp = 32u - m_qidxDynRange;
  uint32_t pval = 0u;
  while (pval < maxp) {
    if (!decBinEP())
      break;
    pval++;
  }
  if (pval < riceCutoff) {
    return (pval << _ricePar) + decBinsEP(_ricePar);
  }
  const uint32_t offs = ((1u << (pval - riceCutoff)) + riceCutoff - 1u) << _ricePar;
  if (pval == maxp) {
    return offs + decBinsEP(m_qidxDynRange);
  }
  return offs + decBinsEP(pval + _ricePar - riceCutoff);
}
