
#pragma once

#include <vector>

#include "byteStream.h"


static constexpr int SCALE_BITS = 15; // units for fractional bit arrays
static constexpr int PROB_BITS = 15; // nominal number of bits to represent probabilities
static constexpr int PROB_BITS_0 = 10; // number of bits to represent 1st estimate
static constexpr int PROB_BITS_1 = 14; // number of bits to represent 2nd estimate
static constexpr uint16_t MASK_0 = ~(~0u << PROB_BITS_0) << (PROB_BITS - PROB_BITS_0);
static constexpr uint16_t MASK_1 = ~(~0u << PROB_BITS_1) << (PROB_BITS - PROB_BITS_1);
static constexpr uint8_t DWS = 8; // default window sizes


struct BinFracBits {
  int32_t operator[](const int _b) const { return intBits[_b]; }
  int32_t intBits[2];
};


class ProbModel {
public:
  static uint32_t getRenormBitsLPS(uint32_t _lps) { return m_RenormTable[_lps >> 3]; }

public:
  ProbModel() : m_state0(uint16_t(1) << (PROB_BITS - 1)), m_state1(m_state0), m_arate0(DWS >> 4), m_arate1(DWS & uint8_t(15)) {}

  void init(const int _qp, const uint16_t _initIdLog2WinSize) {
    const uint8_t initId = _initIdLog2WinSize >> 8;
    const uint8_t log2WinSize = uint8_t(_initIdLog2WinSize & 0xffu);
    init(_qp, initId, log2WinSize);
  }

  void init(const int _qp, const uint8_t _initId, const uint8_t _log2WinSize) {
    const int qpSlope = ((int) _initId >> 3) - 4;
    const int qpOffset = ((int) _initId & 7) * 18 + 1;
    const int initState = ((qpSlope * (_qp - 16)) >> 1) + qpOffset;
    const int clipState = (initState < 1 ? 1 : initState > 127 ? 127 : initState);
    const uint16_t probBin1 = uint16_t(clipState << 8);
    m_state0 = probBin1 & MASK_0;
    m_state1 = probBin1 & MASK_1;
    m_arate0 = uint8_t(2 + (((int) _log2WinSize >> 2) & 3));
    m_arate1 = uint8_t(3 + m_arate0 + ((int) _log2WinSize & 3));
  }

  bool update(bool _bin) {
    m_state0 -= (m_state0 >> m_arate0) & MASK_0;
    m_state1 -= (m_state1 >> m_arate1) & MASK_1;
    if (_bin) {
      m_state0 += (uint16_t(0x7fff) >> m_arate0) & MASK_0;
      m_state1 += (uint16_t(0x7fff) >> m_arate1) & MASK_1;
    }
    return _bin;
  }

  bool isMps() const { return bool((m_state0 + m_state1) >> 15); }

  uint32_t getLps(uint32_t _range) const {
    uint32_t q = (m_state0 + m_state1) >> 8;
    if (q & 0x80u)
      q = q ^ 0xffu;
    return ((q >> 2) * (_range >> 5) >> 1) + 4;
  }

  BinFracBits getFracBits() const { return m_binFracBits[(m_state0 + m_state1) >> 8]; }
  int32_t getFracBits(bool _bin) const { return m_binFracBits[(m_state0 + m_state1) >> 8][_bin]; }
  int32_t getFracBitsUpd(bool _bin) {
    int32_t fb = getFracBits(_bin);
    update(_bin);
    return fb;
  }
  int32_t getFracBitsEP() const { return int32_t(1 << SCALE_BITS); }
  int32_t getFracBitsEP(uint32_t _num) const { return int32_t(_num << SCALE_BITS); }

public:
  static BinFracBits fracBits(uint8_t _state) { return m_binFracBits[_state]; }
  uint8_t state() const { return uint8_t((m_state0 + m_state1) >> 8); }

private:
  static const BinFracBits m_binFracBits[256];
  static const uint32_t m_RenormTable[32];

private:
  uint16_t m_state0;
  uint16_t m_state1;
  uint8_t m_arate0;
  uint8_t m_arate1;
};


class ArithEnc {
public:
  ArithEnc(OByteStream &_obs);
  void start();
  void encBin(const bool _bin, ProbModel &_pm);
  void encBinEP(const bool _bin);
  void encBinsEP(const uint32_t _pattern, uint32_t _num);
  void finish();

private:
  void xWriteOut();

private:
  OByteStream &m_byteStream;
  uint32_t m_low;
  uint32_t m_range;
  uint32_t m_bufferedByte;
  uint32_t m_numBufferedBytes;
  uint32_t m_bitsLeft;
};


class ArithDec {
public:
  ArithDec(IByteStream &_ibs);
  void start();
  bool decBin(ProbModel &_pm);
  bool decBinEP();
  uint32_t decBinsEP(uint32_t _num);
  void finish();

private:
  void xReadIn();

private:
  IByteStream &m_byteStream;
  uint32_t m_range;
  uint32_t m_value;
  int32_t m_bitsNeeded;
};
