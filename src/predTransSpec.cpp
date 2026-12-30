
#include <cmath>
#include <cstring>

#include "entropyCoding.h"
#include "predTransSpec.h"


PredMat::PredMat() : m_blkSize(), m_brdSize(), m_matSize(0), m_shift(0), m_pmat(nullptr) {}

PredMat::PredMat(const Size &_blkSize, const Type _type) :
    m_blkSize(_blkSize), m_brdSize(PredMat::brdSize(_blkSize)), m_matSize((int) m_blkSize.numSamples() * (int) m_brdSize.numSamples()), m_shift(0), m_pmat(new int[m_matSize]) {
  xSetValues(xGetMatrix(m_blkSize, _type));
}

PredMat::PredMat(const Size &_blkSize, std::istream &_is) : PredMat() {
  if (!_is || !_is.good()) {
    ERROR("Invalid input stream.");
  }
  int16_t matW = 0, matH = 0;
  int8_t mode = 0, shift = 0;
  _is.read(reinterpret_cast<char *>(&matW), sizeof(int16_t));
  _is.read(reinterpret_cast<char *>(&matH), sizeof(int16_t));
  _is.read(reinterpret_cast<char *>(&mode), sizeof(int8_t));
  _is.read(reinterpret_cast<char *>(&shift), sizeof(int8_t));
  if (!_is || !_is.good()) {
    ERROR("Could not read matrix header.");
  }
  if (mode != 0) {
    ERROR("Mode (" << mode << ") is not supported.");
  }
  const Size brdSize = PredMat::brdSize(_blkSize);
  const int16_t reqMatW = (int16_t) brdSize.numSamples();
  const int16_t reqMatH = (int16_t) _blkSize.numSamples();
  if (matW != reqMatW || matH != reqMatH) {
    ERROR("Size of transform matrix (" << matW << "x" << matH << ") does not"
                                       << "match expected size of " << reqMatW << "x" << reqMatH << ".");
  }
  const size_t matSize = size_t(matW) * size_t(matH);
  int16_t *data = new int16_t[matSize];
  _is.read(reinterpret_cast<char *>(data), matSize * sizeof(int16_t));
  if (!_is || !_is.good()) {
    ERROR("Could not read all " << matSize << " matrix coefficients.");
  }
  m_blkSize = _blkSize;
  m_brdSize = brdSize;
  m_matSize = (int) matSize;
  m_pmat = new int[m_matSize];
  xSetValues(data, shift);
}

PredMat::PredMat(const PredMat &_pmat) : m_blkSize(_pmat.m_blkSize), m_brdSize(_pmat.m_brdSize), m_matSize(_pmat.m_matSize), m_shift(_pmat.m_shift), m_pmat(new int[m_matSize]) {
  ::memcpy(m_pmat, _pmat.m_pmat, m_matSize * sizeof(int));
}

PredMat::PredMat(PredMat &&_pmat) noexcept : m_blkSize(_pmat.m_blkSize), m_brdSize(_pmat.m_brdSize), m_matSize(_pmat.m_matSize), m_shift(_pmat.m_shift), m_pmat(_pmat.m_pmat) {
  _pmat.m_pmat = nullptr;
}

PredMat::~PredMat() { delete[] m_pmat; }

PredMat &PredMat::operator=(const PredMat &_pmat) {
  delete[] m_pmat;
  m_blkSize = _pmat.m_blkSize;
  m_brdSize = _pmat.m_brdSize;
  m_matSize = _pmat.m_matSize;
  m_shift = _pmat.m_shift;
  m_pmat = new int[m_matSize];
  ::memcpy(m_pmat, _pmat.m_pmat, m_matSize * sizeof(int));
  return *this;
}

PredMat &PredMat::operator=(PredMat &&_pmat) noexcept {
  delete[] m_pmat;
  m_blkSize = _pmat.m_blkSize;
  m_brdSize = _pmat.m_brdSize;
  m_matSize = _pmat.m_matSize;
  m_shift = _pmat.m_shift;
  m_pmat = _pmat.m_pmat;
  _pmat.m_pmat = nullptr;
  return *this;
}

Size PredMat::brdSize(const Size &_blkSize) { return Size(2 * (_blkSize.w + _blkSize.h) + 1, 1); }

void PredMat::xSetValues(const int16_t *_data, const int _shift) {
  m_shift = _shift;
  for (int k = 0; k < m_matSize; k++)
    m_pmat[k] = int(_data[k]);
  delete[] _data;
}

void PredMat::xSetValues(const double *_data) {
  double maxAbs = 0;
  for (int k = 0; k < m_matSize; k++) {
    const double absVal = fabs(_data[k]);
    if (absVal > maxAbs)
      maxAbs = absVal;
  }
  m_shift = (int) floor(log2(double((int64_t(1) << 15) - int64_t(1)) / maxAbs));
  const double scale = double(int64_t(1) << m_shift);
  for (int k = 0; k < m_matSize; k++)
    m_pmat[k] = (int) floor(scale * _data[k] + 0.5);
  delete[] _data;
}

double *PredMat::xGetMatrix(const Size &_blkSize, const Type _type) {
  const Size brdSize = PredMat::brdSize(_blkSize);
  double *pmat = nullptr;
  int pdpc = 0;
  switch (_type) {
    case Type::DC:
    case Type::DC_PDPC: {
      pmat = xGetDCMatrix(_blkSize);
      pdpc = (_type == Type::DC_PDPC ? 3 : 0);
    } break;
    case Type::PLANAR:
    case Type::PLANAR_PDPC: {
      pmat = xGetPlnMatrix(_blkSize);
      pdpc = (_type == Type::PLANAR_PDPC ? 3 : 0);
    } break;
    default:
      ERROR("Unsupported prediction type (" << int(_type) << ").");
  }
  if (pdpc == 3) {
    const int topOffset = 1;
    const int leftOffset = 1 + 2 * m_blkSize.w;
    const int pdpcScale = ((floor_log2(m_blkSize.w) - 2 + floor_log2(m_blkSize.h) - 2 + 2) >> 2);
    double *matRow = pmat;
    for (int y = 0; y < _blkSize.h; y++) {
      const int intWT = 32 >> std::min<int>(31, ((y << 1) >> pdpcScale));
      const double wT = double(intWT) / 64.0;
      for (int x = 0; x < _blkSize.w; x++, matRow += brdSize.numSamples()) {
        const int intWL = 32 >> std::min<int>(31, ((x << 1) >> pdpcScale));
        const double wL = double(intWL) / 64.0;
        for (int k = 0; k < brdSize.w; k++)
          matRow[k] *= (1.0 - wT - wL);
        matRow[x + topOffset] += wT;
        matRow[y + leftOffset] += wL;
      }
    }
  } else if (pdpc) {
    ERROR("Not yet implemented pdpc type (" << pdpc << ").");
  }
  return pmat;
}

double *PredMat::xGetDCMatrix(const Size &_blkSize) {
  const Size brdSize = PredMat::brdSize(_blkSize);
  const int begTop = 1;
  const int endTop = begTop + _blkSize.w;
  const int begLeft = endTop + _blkSize.w;
  const int endLeft = begLeft + _blkSize.h;
  const int endBrd = endLeft + _blkSize.h;
  const double dcVal = 1.0 / double(_blkSize.w + _blkSize.h);
  double *pmat = new double[_blkSize.numSamples() * brdSize.numSamples()];
  double *row = pmat;
  for (int k = 0; k < (int) _blkSize.numSamples(); k++, row += brdSize.numSamples()) {
    for (int i = 0; i < begTop; i++)
      row[i] = 0.0;
    for (int i = begTop; i < endTop; i++)
      row[i] = dcVal;
    for (int i = endTop; i < begLeft; i++)
      row[i] = 0.0;
    for (int i = begLeft; i < endLeft; i++)
      row[i] = dcVal;
    for (int i = endLeft; i < endBrd; i++)
      row[i] = 0.0;
  }
  return pmat;
}

double *PredMat::xGetPlnMatrix(const Size &_blkSize) {
  const Size brdSize = PredMat::brdSize(_blkSize);
  const int top = 1;
  const int topRight = top + _blkSize.w;
  const int left = topRight + _blkSize.w;
  const int botLeft = left + _blkSize.h;
  double *pmat = new double[_blkSize.numSamples() * brdSize.numSamples()];
  double *row = pmat;
  for (int y = 0; y < _blkSize.h; y++)
    for (int x = 0; x < _blkSize.w; x++, row += brdSize.numSamples()) {
      for (int k = 0; k < brdSize.w; k++)
        row[k] = 0.0;
      row[top + x] = double(_blkSize.h - 1 - y) / double(2 * _blkSize.h);
      row[topRight] = double(1 + x) / double(2 * _blkSize.w);
      row[left + y] = double(_blkSize.w - 1 - x) / double(2 * _blkSize.w);
      row[botLeft] = double(1 + y) / double(2 * _blkSize.h);
    }
  if (_blkSize.numSamples() > 32)
    return xAddRefFilter(_blkSize, pmat);
  return pmat;
}

double *PredMat::xAddRefFilter(const Size &_blkSize, double *_pmat) {
  const Size brdSize = PredMat::brdSize(_blkSize);
  const int numBrd = (int) brdSize.w;
  const int sizeBrd = numBrd * numBrd;
  const int topLeft = 0;
  const int begTop = 1;
  const int endTop = begTop + 2 * _blkSize.w - 1;
  const int begLeft = endTop + 1;
  const int endLeft = begLeft + 2 * _blkSize.h - 1;
  double *rmat = new double[sizeBrd];
  double *row = nullptr;
  for (int k = 0; k < sizeBrd; k++) {
    rmat[k] = 0.0;
  }
  // top left
  {
    row = rmat;
    row[topLeft] = 0.5;
    row[begTop] = 0.25;
    row[begLeft] = 0.25;
  }
  // top
  {
    for (int x = begTop; x < endTop; x++) {
      row = rmat + x * numBrd;
      row[x - 1] = 0.25;
      row[x] = 0.5;
      row[x + 1] = 0.25;
    }
    row = rmat + endTop * numBrd;
    row[endTop] = 1.0;
  }
  // left
  {
    row = rmat + begLeft * numBrd;
    row[topLeft] = 0.25;
    row[begLeft] = 0.5;
    row[begLeft + 1] = 0.25;
    for (int y = begLeft + 1; y < endLeft; y++) {
      row = rmat + y * numBrd;
      row[y - 1] = 0.25;
      row[y] = 0.5;
      row[y + 1] = 0.25;
    }
    row = rmat + endLeft * numBrd;
    row[endLeft] = 1.0;
  }

  // multiply
  const int numBlk = (int) _blkSize.numSamples();
  double *pmat = new double[_blkSize.numSamples() * brdSize.numSamples()];
  double *rrow = pmat;
  double *arow = _pmat;
  for (int r = 0; r < numBlk; r++, rrow += numBrd, arow += numBrd)
    for (int c = 0; c < numBrd; c++) {
      double *bcol = rmat + c;
      double res = 0.0;
      for (int k = 0; k < numBrd; k++, bcol += numBrd)
        res += arow[k] * *bcol;
      rrow[c] = res;
    }
  delete[] _pmat;
  delete[] rmat;
  return pmat;
}


TransMat::TransMat() : m_size(), m_dim((int) m_size.numSamples()), m_numCoeff(m_dim * m_dim), m_shift(0), m_fwdTMat(nullptr), m_invTMat(nullptr) {}

TransMat::TransMat(const Size &_blkSize, const Type _hor, const Type _ver) :
    m_size(_blkSize), m_dim((int) m_size.numSamples()), m_numCoeff(m_dim * m_dim), m_shift(0), m_fwdTMat(new int[m_numCoeff]), m_invTMat(new int[m_numCoeff]) {
  xSetValues(xGetMatrix(_blkSize, _hor, _ver));
  xSetInverse();
}

TransMat::TransMat(const Size &_blkSize, std::istream &_is) : TransMat() {
  if (!_is || !_is.good()) {
    ERROR("Invalid input stream.");
  }
  int16_t matW = 0, matH = 0;
  int8_t mode = 0, shift = 0;
  _is.read(reinterpret_cast<char *>(&matW), sizeof(int16_t));
  _is.read(reinterpret_cast<char *>(&matH), sizeof(int16_t));
  _is.read(reinterpret_cast<char *>(&mode), sizeof(int8_t));
  _is.read(reinterpret_cast<char *>(&shift), sizeof(int8_t));
  if (!_is || !_is.good()) {
    ERROR("Could not read matrix header.");
  }
  if (mode != 0) {
    ERROR("Mode (" << mode << ") is not supported.");
  }
  const int16_t reqMatW = (int16_t) _blkSize.numSamples();
  const int16_t reqMatH = (int16_t) _blkSize.numSamples();
  if (matW != reqMatW || matH != reqMatH) {
    ERROR("Size of transform matrix (" << matW << "x" << matH << ") does not"
                                       << "match expected size of " << reqMatW << "x" << reqMatH << ".");
  }
  const size_t matSize = size_t(matW) * size_t(matH);
  int16_t *data = new int16_t[matSize];
  _is.read(reinterpret_cast<char *>(data), matSize * sizeof(int16_t));
  if (!_is || !_is.good()) {
    ERROR("Could not read all " << matSize << " matrix coefficients.");
  }
  m_size = _blkSize;
  m_dim = (int) m_size.numSamples();
  m_numCoeff = m_dim * m_dim;
  m_fwdTMat = new int[m_numCoeff];
  m_invTMat = new int[m_numCoeff];
  xSetValues(data, shift, mode);
  xSetInverse();
}

TransMat::TransMat(const TransMat &_tmat) :
    m_size(_tmat.m_size), m_dim(_tmat.m_dim), m_numCoeff(_tmat.m_numCoeff), m_shift(_tmat.m_shift), m_fwdTMat(new int[m_numCoeff]), m_invTMat(new int[m_numCoeff]) {
  ::memcpy(m_fwdTMat, _tmat.m_fwdTMat, m_numCoeff * sizeof(int));
  ::memcpy(m_invTMat, _tmat.m_invTMat, m_numCoeff * sizeof(int));
}

TransMat::TransMat(TransMat &&_tmat) noexcept : m_size(_tmat.m_size), m_dim(_tmat.m_dim), m_numCoeff(_tmat.m_numCoeff), m_shift(_tmat.m_shift), m_fwdTMat(_tmat.m_fwdTMat), m_invTMat(_tmat.m_invTMat) {
  _tmat.m_fwdTMat = nullptr;
  _tmat.m_invTMat = nullptr;
}

TransMat::~TransMat() {
  delete[] m_fwdTMat;
  delete[] m_invTMat;
}

TransMat &TransMat::operator=(const TransMat &_tmat) {
  delete[] m_fwdTMat;
  delete[] m_invTMat;
  m_size = _tmat.m_size;
  m_dim = _tmat.m_dim;
  m_numCoeff = _tmat.m_numCoeff;
  m_shift = _tmat.m_shift;
  m_fwdTMat = new int[m_numCoeff];
  m_invTMat = new int[m_numCoeff];
  ::memcpy(m_fwdTMat, _tmat.m_fwdTMat, m_numCoeff * sizeof(int));
  ::memcpy(m_invTMat, _tmat.m_invTMat, m_numCoeff * sizeof(int));
  return *this;
}

TransMat &TransMat::operator=(TransMat &&_tmat) noexcept {
  delete[] m_fwdTMat;
  delete[] m_invTMat;
  m_size = _tmat.m_size;
  m_dim = _tmat.m_dim;
  m_numCoeff = _tmat.m_numCoeff;
  m_shift = _tmat.m_shift;
  m_fwdTMat = _tmat.m_fwdTMat;
  m_invTMat = _tmat.m_invTMat;
  _tmat.m_fwdTMat = nullptr;
  _tmat.m_invTMat = nullptr;
  return *this;
}

void TransMat::xSetValues(const double *_data) {
  double maxAbs = 0;
  for (int k = 0; k < m_numCoeff; k++) {
    const double absVal = fabs(_data[k]);
    if (absVal > maxAbs)
      maxAbs = absVal;
  }
  m_shift = (int) floor(log2(double((int64_t(1) << 15) - int64_t(1)) / maxAbs));
  const double scale = double(int64_t(1) << m_shift);
  for (int k = 0; k < m_numCoeff; k++)
    m_fwdTMat[k] = (int) floor(scale * _data[k] + 0.5);
  delete[] _data;
}

void TransMat::xSetValues(const int16_t *_data, const int _shift, const bool _sorted) {
  m_shift = _shift;
  if (_sorted) {
    const Scan scan(m_size);
    const int16_t *src = _data;
    for (int bid = 0; bid < m_dim; bid++, src += m_dim) {
      int *des = m_fwdTMat + size_t(scan[bid].pos) * size_t(m_dim);
      for (int k = 0; k < m_dim; k++)
        des[k] = int(src[k]);
    }
  } else {
    for (int k = 0; k < m_numCoeff; k++)
      m_fwdTMat[k] = int(_data[k]);
  }
  delete[] _data;
}

double *TransMat::xGetMatrix(const Size &_blkSize, const Type _hor, const Type _ver) {
  const int64_t size = _blkSize.numSamples();
  const double *horMat = xGetMatrix(_blkSize.w, _hor);
  const double *verMat = xGetMatrix(_blkSize.h, _ver);
  double *cmbMat = new double[size * size];
  const double *verRow = verMat;
  double *desRow = cmbMat;
  for (int yVer = 0; yVer < _blkSize.h; yVer++, verRow += _blkSize.h, desRow += _blkSize.w * size)
    for (int xVer = 0; xVer < _blkSize.h; xVer++) {
      const double scale = verRow[xVer];
      const double *horRow = horMat;
      double *subRow = desRow + size_t(_blkSize.w) * xVer;
      for (int yHor = 0; yHor < _blkSize.w; yHor++, horRow += _blkSize.w, subRow += size)
        for (int xHor = 0; xHor < _blkSize.w; xHor++)
          subRow[xHor] = scale * horRow[xHor];
    }
  delete[] horMat;
  delete[] verMat;
  return cmbMat;
}

double *TransMat::xGetMatrix(const int _size, const Type _type) {
  const double pi = 3.1415926535897932384626433832795;
  double *tmat = new double[size_t(_size) * size_t(_size)];
  switch (_type) {
    case Type::DCT2: {
      const double rowScale0 = sqrt(1.0 / double(_size));
      const double rowScaleN = sqrt(2.0 / double(_size));
      const double piOverN = pi / double(_size);
      double *row = tmat;
      for (int y = 0; y < _size; y++, row += _size) {
        const double argScale = double(y) * piOverN;
        const double rowScale = (y ? rowScaleN : rowScale0);
        for (int x = 0; x < _size; x++)
          row[x] = rowScale * cos(argScale * (double(x) + 0.5));
      }
    } break;
    case Type::DST7: {
      const double rowScale = sqrt(4.0 / double(size_t(2) * size_t(_size) + 1));
      const double piOver2N1 = pi / double(size_t(2) * size_t(_size) + 1);
      double *row = tmat;
      for (int y = 0; y < _size; y++, row += _size) {
        const double argScale = double(size_t(2) * size_t(y) + 1) * piOver2N1;
        for (int x = 0; x < _size; x++)
          row[x] = rowScale * sin(argScale * (double(size_t(x) + 1)));
      }
    } break;
    default:
      ERROR("Unsupported transform type (" << int(_type) << ").");
  }
  return tmat;
}

void TransMat::xSetInverse() {
  int *des = m_invTMat;
  for (int y = 0; y < m_dim; y++, des += m_dim) {
    const int *src = m_fwdTMat + y;
    for (int x = 0; x < m_dim; x++, src += m_dim)
      des[x] = *src;
  }
}


PredTransSpec::PredTransSpec() : m_blkSize(), m_numPred(0), m_numTrans(0), m_pred(), m_trans() {}

PredTransSpec::PredTransSpec(std::istream &_is) : PredTransSpec() {
  if (!_is || !_is.good()) {
    ERROR("Invalid input stream.");
  }
  int16_t magic = 0, blkW = 0, blkH = 0;
  int8_t numPred = 0, numTrans = 0;
  _is.read(reinterpret_cast<char *>(&magic), sizeof(int16_t));
  _is.read(reinterpret_cast<char *>(&blkW), sizeof(int16_t));
  _is.read(reinterpret_cast<char *>(&blkH), sizeof(int16_t));
  _is.read(reinterpret_cast<char *>(&numPred), sizeof(int8_t));
  _is.read(reinterpret_cast<char *>(&numTrans), sizeof(int8_t));
  if (!_is || !_is.good()) {
    ERROR("Could not read predTrans header.");
  }
  if (magic != 0x0815) {
    ERROR("Incorrect magic number.");
  }
  const Size blkSize = Size(blkW, blkH);
  std::vector<PredMat *> pred;
  std::vector<TransMat *> trans;
  for (int pid = 0; pid < numPred; pid++) {
    pred.push_back(new PredMat(blkSize, _is));
    for (int tid = 0; tid < numTrans; tid++) {
      trans.push_back(new TransMat(blkSize, _is));
    }
  }
  if (!_is || !_is.good()) {
    ERROR("Could not read predTrans data.");
  }
  m_blkSize = blkSize;
  m_numPred = numPred;
  m_numTrans = numTrans;
  m_pred = pred;
  m_trans = trans;
}

PredTransSpec::~PredTransSpec() {
  for (PredMat *pr: m_pred)
    delete pr;
  for (TransMat *tr: m_trans)
    delete tr;
}
