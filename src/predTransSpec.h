
#pragma once

#include <iostream>
#include <vector>

#include "block.h"


class PredMat {
public:
  enum class Type { DC = 0, DC_PDPC = 1, PLANAR = 2, PLANAR_PDPC = 3, USER_DEFINED = 255 };

public:
  PredMat();
  PredMat(const Size &_blkSize, const Type _type);
  PredMat(const Size &_blkSize, std::istream &_is);
  PredMat(const PredMat &_pmat);
  PredMat(PredMat &&_pmat) noexcept;
  ~PredMat();

  PredMat &operator=(const PredMat &_pmat);
  PredMat &operator=(PredMat &&_pmat) noexcept;

  bool valid() const { return m_matSize > 0; }
  const Size &blkSize() const { return m_blkSize; }
  const Size &brdSize() const { return m_brdSize; }
  int matSize() const { return m_matSize; }
  int shift() const { return m_shift; }
  const int *prdMat() const { return m_pmat; }

  static Size brdSize(const Size &_blkSize);

private:
  void xSetValues(const int16_t *_data, const int _shift);
  void xSetValues(const double *_data);
  double *xGetMatrix(const Size &_blkSize, const Type _type);
  double *xGetDCMatrix(const Size &_blkSize);
  double *xGetPlnMatrix(const Size &_blkSize);
  double *xAddRefFilter(const Size &_blkSize, double *_pmat);

private:
  Size m_blkSize;
  Size m_brdSize;
  int m_matSize;
  int m_shift;
  int *m_pmat;
};


class TransMat {
public:
  enum class Type { DCT2 = 0, DST7 = 1, USER_DEFINED };

public:
  TransMat();
  TransMat(const Size &_blkSize, const Type _hor, const Type _ver);
  TransMat(const Size &_blkSize, std::istream &_is);
  TransMat(const TransMat &_tmat);
  TransMat(TransMat &&_tmat) noexcept;
  ~TransMat();

  TransMat &operator=(const TransMat &_tmat);
  TransMat &operator=(TransMat &&_tmat) noexcept;

  bool valid() const { return m_dim > 0; }
  const Size &size() const { return m_size; }
  int dim() const { return m_dim; }
  int numCoeff() const { return m_numCoeff; }
  int shift() const { return m_shift; }
  const int *fwdMat() const { return m_fwdTMat; }
  const int *invMat() const { return m_invTMat; }

private:
  void xSetValues(const double *_data);
  void xSetValues(const int16_t *_data, const int _shift, const bool _sorted);
  double *xGetMatrix(const Size &_blkSize, const Type _hor, const Type _ver);
  double *xGetMatrix(const int _size, const Type _type);
  void xSetInverse();

private:
  Size m_size;
  int m_dim;
  int m_numCoeff;
  int m_shift;
  int *m_fwdTMat;
  int *m_invTMat;
};


class PredTransSpec {
public:
  PredTransSpec();
  PredTransSpec(std::istream &_is);
  ~PredTransSpec();

  const Size &blkSize() const { return m_blkSize; }
  int numPred() const { return m_numPred; }
  int numTrans() const { return m_numTrans; }

  const PredMat *predMat(const int _pid) const {
    if (_pid >= 0 && _pid < m_numPred)
      return m_pred[_pid];
    return nullptr;
  }
  const TransMat *transMat(const int _pid, const int _tid) const {
    if (_pid >= 0 && _pid < m_numPred && _tid >= 0 && _tid < m_numTrans)
      return m_trans[_pid * m_numTrans + _tid];
    return nullptr;
  }

private:
  Size m_blkSize;
  int m_numPred;
  int m_numTrans;
  std::vector<PredMat *> m_pred;
  std::vector<TransMat *> m_trans;
};
