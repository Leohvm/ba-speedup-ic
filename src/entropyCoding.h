
#pragma once

#include <cassert>

#include "arithCoding.h"
#include "bitStream.h"
#include "block.h"
#include "picHeader.h"
#include "prediction.h"


class CtxSet {
public:
  CtxSet(const uint16_t _offset, const uint16_t _size);
  CtxSet(const CtxSet &_ctxSet);
  CtxSet(std::initializer_list<CtxSet> _ctxSets);
  uint16_t size() const { return m_size; }
  uint16_t operator()() const { return m_offset; }
  uint16_t operator()(const uint16_t _inc) const {
    assert(_inc <= m_size);
    return m_offset + _inc;
  }
  bool operator==(const CtxSet &_cset) const { return (m_offset == _cset.m_offset && m_size == _cset.m_size); }
  bool operator!=(const CtxSet &_cset) const { return (m_offset != _cset.m_offset || m_size != _cset.m_size); }

private:
  uint16_t m_offset;
  uint16_t m_size;
};


class CtxSetCfg {
public:
  static const CtxSet Cbf;
  static const CtxSet CoeffGroupCbf;
  static const CtxSet LastX;
  static const CtxSet LastY;
  static const CtxSet SigFlag[3]; // [ state clusters ]
  static const CtxSet Gt1Flag;
  static const CtxSet ParFlag;
  static const CtxSet Gt3Flag;
  static const CtxSet PredId;
  static const CtxSet TransId;
  static const uint32_t NumberOfContexts;

public:
  static const std::vector<uint16_t> &getInitTable(const uint32_t _initId);

private:
  static CtxSet addCtxSet(std::initializer_list<std::initializer_list<uint8_t>> _initSets);

private:
  static const uint32_t sm_numInitTables = 3;
  static std::vector<std::vector<uint16_t>> sm_initTables;
};


class Ctx;
class SubCtx {
  friend class Ctx;

public:
  SubCtx(const Ctx &_ctx, const CtxSet &_ctxSet) : m_ctx(_ctx), m_ctxSet(_ctxSet) {}
  SubCtx(const SubCtx &_subCtx) : m_ctx(_subCtx.m_ctx), m_ctxSet(_subCtx.m_ctxSet) {}
  const SubCtx &operator=(const SubCtx &) = delete;

private:
  const Ctx &m_ctx;
  const CtxSet m_ctxSet;
};


class Ctx : public CtxSetCfg {
public:
  Ctx();
  Ctx(const Ctx &_ctx);
  Ctx(Ctx &&_ctx) noexcept;
  ~Ctx();

  void init(const int _qp, const uint32_t _initId);

  Ctx &operator=(const Ctx &_ctx);
  Ctx &operator=(Ctx &&_ctx) noexcept;
  SubCtx operator=(SubCtx &&_sub);

  void swap(Ctx &_ctx);

  const ProbModel &operator[](const uint16_t _id) const { return m_pmBuffer[_id]; }
  ProbModel &operator[](const uint16_t _id) { return m_pmBuffer[_id]; }

  BinFracBits getFracBits(const uint16_t _id) const { return m_pmBuffer[_id].getFracBits(); }
  int32_t getFracBits(const uint16_t _id, const int _b) const { return m_pmBuffer[_id].getFracBits(_b); }

private:
  ProbModel *m_pmBuffer;
};


class CtxStates {
private:
  static CtxSet _init(const CtxSet &_ctxSet, uint16_t &_num);

public:
  static const CtxSet Cbf;
  static const CtxSet CoeffGroupCbf;
  static const CtxSet LastX;
  static const CtxSet LastY;
  static const CtxSet SigFlag[3]; // [ state clusters ]
  static const CtxSet Gt1Flag;
  static const CtxSet ParFlag;
  static const CtxSet Gt3Flag;
  static const uint16_t NumberOfContexts;

public:
  CtxStates();
  CtxStates(const Ctx &_ctx);
  CtxStates(const CtxStates &_ctxStates);
  CtxStates(CtxStates &&_ctxStates) noexcept;
  CtxStates(uint8_t *_memory); // be carful (memory is directly used and must be kept alive)
  ~CtxStates();

  CtxStates &operator=(const CtxStates &_ctx);
  CtxStates &operator=(CtxStates &&_ctx) noexcept;

  void initFrom(const Ctx &_ctx);
  void copyFrom(const uint8_t *_mem);
  void copyTo(uint8_t *_mem) const;

  const uint8_t *data() const { return m_states; }
  static uint16_t size() { return CtxStates::NumberOfContexts; }

  BinFracBits fracBits(const uint16_t _idx) const {
    if (_idx >= NumberOfContexts) {
      ERROR("Index outside valid range.")
    }
    return ProbModel::fracBits(m_states[_idx]);
  }

private:
  void _add(const CtxSet &_des, const CtxSet &_src, const Ctx &_ctx);

private:
  uint8_t *m_mem;
  uint8_t *m_states;
};


struct ScanPos {
  int x, y, d, pos, numn, n[5];
};

class Scan {
public:
  Scan();
  Scan(const Size &_blkSize);
  Scan(const Scan &_scan);
  Scan(Scan &&_scan) noexcept;
  ~Scan();

  Scan &operator=(const Scan &_scan);
  Scan &operator=(Scan &&_scan) noexcept;
  Scan &init(const Size &_blkSize);

  const ScanPos *scanData() const { return m_scanPos; }
  const ScanPos &operator[](const int _scanIdx) const { return m_scanPos[_scanIdx]; }
  ScanPos &operator[](const int _scanIdx) { return m_scanPos[_scanIdx]; }

  const Size &blockSize() const { return m_blkSize; }
  int numCoeff() const { return (int) m_blkSize.numSamples(); }
  const Size &log2CGSize() const { return m_log2CGSize; }
  int log2CGHor() const { return (int) m_log2CGSize.w; }
  int log2CGVer() const { return (int) m_log2CGSize.h; }
  int log2CGTot() const { return int(m_log2CGSize.w + m_log2CGSize.h); }

private:
  Size m_blkSize;
  Size m_log2CGSize;
  ScanPos *m_scanPos;
};


class EntropyCodingBase {
protected:
  EntropyCodingBase(const AvailableBlocks *avail);
  void init(const PicHeader &_ph);
  void uninit();
  void updateState(int &_state, const int _qidx) { _state = int((m_stateTransTab >> ((_state << 3) + ((_qidx & 1) << 2))) & 15); }

public:
  const Scan &getScan() const { return m_scan; }
  const Ctx &getCtx() const { return m_ctx; }

protected:
  std::vector<int> getMPMs(const Pos &_pos) const;

public:
  static const uint32_t riceCutoff = 5;
  static const std::vector<int> lastPrefixCtx;
  static const std::vector<uint32_t> riceParsTable;
  static const int state2set[8];
  static const uint64_t stateTransTabs[3];

protected:
  uint64_t m_stateTransTab;
  uint32_t m_qidxDynRange;
  Size m_blkSize;
  Ctx m_ctx;
  Scan m_scan;
  std::vector<int> m_lastGroups;
  std::vector<int> m_minInLastGroup;
  const AvailableBlocks *m_avail;
};


struct CCtx {
  CCtx(const int *_qidx, const ScanPos &_sp, const bool _last) {
    int sum = 0;
    int num = 0;
    int tot = 0;
    for (int k = 0; k < _sp.numn; k++) {
      int qabs = abs(_qidx[_sp.n[k]]);
      sum += std::min(4 + (qabs & 1), qabs);
      num += int(!!qabs);
      tot += qabs;
    }
    ctxSig = uint16_t(_sp.d < 2 ? 8 : _sp.d < 5 ? 4 : 0);
    ctxSig += uint16_t(std::min<int>((sum + 1) >> 1, 3));
    ctxGtx = uint16_t(_last ? 0 : 1 + (_sp.d < 1 ? 15 : _sp.d < 3 ? 10 : _sp.d < 10 ? 5 : 0));
    ctxGtx += uint16_t(std::min<int>(sum - num, 4));
    sumAbs = int32_t(tot);
  }

  uint16_t ctxSig;
  uint16_t ctxGtx;
  int32_t sumAbs;
};


class EntropyEncoder : public EntropyCodingBase {
public:
  EntropyEncoder(OByteStream &_os, AvailableBlocks *avail);

  const Ctx &getCtx() const { return EntropyCodingBase::m_ctx; }
  Ctx &getCtx() { return EntropyCodingBase::m_ctx; }

  void startCounting() {
    m_storedCtx = EntropyCodingBase::m_ctx;
    m_countOnly = true;
    m_sumFracBits = 0;
  }
  int64_t stopCounting() {
    m_storedCtx.swap(EntropyCodingBase::m_ctx);
    m_countOnly = false;
    return m_sumFracBits;
  }

  void initPicture(const PicHeader &_ph);
  void finishPicture();
  void writeBlock(const Pos &_pos, const Block &_blk, const int _prId, const int _trId);
  int32_t estTrIdx(const int _trId);
  double estPrIdx(const Pos &_pos, const int _prId);
  double estBlock(const Block &_blk, const int _trId);

private:
  void xWriteBlock(const Block &_blk, const int _tidx, const bool skipTransId);
  void xWriteQIndexes2D(const int *_qidx, const int _tidx, const bool skipTransId);
  void xWriteTransId(const int _trId);
  void xWritePredId(const Pos &_pos, const int _prId);
  void xWriteLastPos(const int _val, const int _dim, const CtxSet &_ctxSet);
  void xWriteQIndex(const int _val, const int _state, const CCtx &_cctx, const bool _inferSig);
  void xWriteQBypass(const int _val, const int _state, const CCtx &_cctx);
  void xEncRiceEG0(const uint32_t _val, const uint32_t _ricePar);

private:
  bool encBin(const bool _bin, const uint16_t _ctxId) {
    if (m_countOnly) {
      m_sumFracBits += m_ctx[_ctxId].getFracBitsUpd(_bin);
      return _bin;
    }
    m_aenc.encBin(_bin, m_ctx[_ctxId]);
    return _bin;
  }
  bool encBinEP(const bool _bin) {
    if (m_countOnly) {
      m_sumFracBits += (1 << SCALE_BITS);
      return _bin;
    }
    m_aenc.encBinEP(_bin);
    return _bin;
  }
  uint32_t encBinsEP(const uint32_t _val, const uint32_t _num) {
    if (m_countOnly) {
      m_sumFracBits += (int64_t(_num) << SCALE_BITS);
      return _val;
    }
    m_aenc.encBinsEP(_val, _num);
    return _val;
  }

private:
  ArithEnc m_aenc;
  Ctx m_storedCtx;
  bool m_countOnly;
  int64_t m_sumFracBits;
};


class EntropyDecoder : public EntropyCodingBase {
public:
  EntropyDecoder(IByteStream &_is, AvailableBlocks *avail);

  const Ctx &getCtx() const { return EntropyCodingBase::m_ctx; }
  Ctx &getCtx() { return EntropyCodingBase::m_ctx; }

  void initPicture(const PicHeader &_ph);
  void finishPicture();
  void readBlock(const Pos &_pso, Block &_blk, int &_prId, int &_trId);

private:
  void xReadBlock(Block &_blk, int &_tidx);
  void xReadQIndexes2D(int *_qidx, int &_tidx);
  int xReadPredId(const Pos &_pos);
  int xReadTransId();
  int xReadLastPos(const int _dim, const CtxSet &_ctxSet);
  int xReadQIndex(const int _state, const CCtx &_cctx, const bool _inferSig);
  int xReadQBypass(const int _state, const CCtx &_cctx);
  uint32_t xDecRiceEG0(const uint32_t _ricePar);

private:
  bool decBin(const uint16_t _ctxId) { return m_adec.decBin(m_ctx[_ctxId]); }
  bool decBinEP() { return m_adec.decBinEP(); }
  uint32_t decBinsEP(const uint32_t _num) { return m_adec.decBinsEP(_num); }

private:
  ArithDec m_adec;
};
