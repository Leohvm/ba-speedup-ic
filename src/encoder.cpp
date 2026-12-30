#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <vector>

#include "encoder.h"


EncPars::EncPars() :
    blockSize(8, 8), bitDepth(10), qp(22), qtDepth(4), trCoeffBitDepth(16), trCoeffBitDepthEnc(0), quantMethod(2), roundingOffset(0.5), lambdaScale(1.0), numModes(1), verbose(false), training(false),
    pruning(0) {}

void EncPars::check() {
  std::cout << "Checking EncPars" << std::endl;
  if ((1 << floor_log2(blockSize.w)) != blockSize.w || blockSize.w < 4 || blockSize.w > 64 || (1 << floor_log2(blockSize.h)) != blockSize.h || blockSize.h < 4 || blockSize.h > 64) {
    ERROR("Invalid block size (" << blockSize << "). "
                                 << "Valid sizes are inetger powers of 2, from 4 to 64.");
  }
  if (bitDepth < 8 || bitDepth > 14) {
    ERROR("Invalid bit depth (" << bitDepth << "); "
                                << "Valid range is [8;14].");
  }
  if (qp < -6 * (bitDepth - 8) || qp > 64) {
    ERROR("Invalid quantization parameter (" << qp << ") for " << bitDepth << "-bit video. "
                                             << "Valid range for " << bitDepth << "-bit video is [" << -6 * (bitDepth - 8) << ";64].");
  }
  if (qtDepth < 0 || qtDepth > 7) {
    ERROR("Invalid QT depth (" << qtDepth << "). "
                               << "Valid range is [0;7].");
  }
  if (trCoeffBitDepth < 8 || trCoeffBitDepth > 32) {
    ERROR("Invalid transform coefficient bit depth (" << trCoeffBitDepth << "). "
                                                      << "Valid range is [8;32].");
  }
  if (trCoeffBitDepthEnc && (trCoeffBitDepthEnc < 8 || trCoeffBitDepthEnc > 32)) {
    ERROR("Invalid encoder transform coefficient bit depth (" << trCoeffBitDepthEnc << "). "
                                                              << "Valid range is [0]+[8;32].");
  }
  if (quantMethod < 0 || quantMethod > 3) {
    ERROR("Invalid quantization method (" << quantMethod << "). "
                                          << "Valid range is [0;3].");
  }
  if (roundingOffset < 0.0 || roundingOffset > 0.5) {
    ERROR("Invalid rounding offset (" << roundingOffset << "). "
                                      << "Valid range is [0.0;0.5].");
  }
  if (lambdaScale < 0.1 || lambdaScale > 10.0) {
    ERROR("Invalid lambda scale factor (" << lambdaScale << "). "
                                          << "Valid range is [0.1;10.0].");
  }
  if (pruning < 0 || pruning > 10) {
    ERROR("Invalid pruning Method (" << pruning << "). "
                                     << "Valid range is [0;10].");
  }
  if (path.empty() && training) {
    ERROR("path is a empty string! Current path: " << path)
  }
  std::cout << path << training << std::endl;
  if ((path.size() >= 4) && (path.compare(path.size() - 4, 4, ".csv") == 0) && training) {
    ERROR("path has a invalid File-Ending (not .csv), current path: " << path)
  }
}


EncControl::EncControl() : trCoeffBitDepthEnc(0), roundingOffset(0.0), rdoq(false), verbose(false), training(false), pruning(0), qp(0), lambda(0.0), path() {}


EncControl::EncControl(const EncPars &_pars) :
    trCoeffBitDepthEnc(_pars.trCoeffBitDepthEnc ? _pars.trCoeffBitDepthEnc : _pars.trCoeffBitDepth), roundingOffset(_pars.roundingOffset), rdoq(_pars.quantMethod), verbose(_pars.verbose),
    training(_pars.training), pruning(_pars.pruning), qp(_pars.qp), lambda /*qstep^2*/ (exp2(double(_pars.qp + 6 * (_pars.bitDepth - 8) - 4) / 3.0)), path(_pars.path) {
#if 1 // VTM
  lambda *= 0.57 * exp2(-8.0 / 3.0); // about 0.78 * (ln2/6)
#else
  lambda *= log(2.0) / 6.0;
#endif
  lambda *= (_pars.quantMethod > 1 ? exp2(0.25 / 3.0) : 1.0);
  lambda *= _pars.lambdaScale;
  lambda = double_t(float(lambda)); // just for reprocebility
}


Encoder::Encoder(const EncPars &_pars) :
    m_encCtrl(_pars), m_picHeader(_pars), m_byteStream(), m_entropyEnc(m_byteStream, &m_availBlks), m_prediction(), m_gradient(), m_transform(), m_quantizer(), m_availBlks(), m_orgPic(), m_recPic(),
    m_orgBlk(_pars.blockSize), m_prdBlk(_pars.blockSize), m_orgRes(_pars.blockSize), m_tmpBlk(_pars.blockSize), m_encResBuffer{EncResult(_pars.blockSize), EncResult(_pars.blockSize)},
    m_modeTest(m_encResBuffer + 0), m_modeBest(m_encResBuffer + 1), m_distShift(8), m_distAdd((1 << m_distShift) >> 1), m_distScale(int64_t(1) << (SCALE_BITS + m_distShift)), m_outOrgPrdData(nullptr),
    m_tmpCtxStates(), m_numModes(_pars.numModes) {
  m_distScale = int64_t(double(m_distScale) / m_encCtrl.lambda + 0.5);
}


Encoder::~Encoder() {}


size_t Encoder::encodePic(const Image &_img, std::ostream &_os) {
  //----- initialize -----
  xInitPicture(_img, _os);
  xInitLambda();

  //----- main encoding -----
  int qtDepth = m_picHeader.qtDepth();
  for (Pos pos; pos.y < m_picHeader.frmSize().h; pos.y += m_picHeader.blkSize().h << qtDepth)
    for (pos.x = 0; pos.x < m_picHeader.frmSize().w; pos.x += m_picHeader.blkSize().w << qtDepth)
      xEncodeQtBlock(pos, qtDepth);

  //----- finish picture -----
  return xFinishPicture();
}


Image Encoder::getRecPic(const ImgFormat &_fmt) const {
  if (!m_picHeader.picSize().numSamples()) {
    return Image(ImgFormat());
  }
  return m_recPic(m_picHeader.picSize()).toImage(m_picHeader.bitDepth(), _fmt);
}


void Encoder::xInitPicture(const Image &_img, std::ostream &_os) {
  //----- update picture header -----
  m_picHeader.setPicSize(_img.size());

  //----- re-create picture arrays and initialize original picture -----
  m_orgPic.recreate(m_picHeader.frmSize());
  m_recPic.recreate(m_picHeader.frmSize());
  m_orgPic(m_picHeader.picSize()).fromImage(_img, m_picHeader.bitDepth());
  m_orgPic.pad(m_picHeader.picSize());

  //----- init byte stream, write header, init entropy encoder, prediction -----
  m_byteStream.init(_os);
  m_picHeader.write(m_byteStream);
  m_entropyEnc.initPicture(m_picHeader);
  m_prediction.initPicture(m_picHeader, m_availBlks, m_recPic);
  m_gradient.initPicture(m_picHeader, m_availBlks, m_recPic, m_orgPic);
  m_transform.initPicture(m_picHeader, &m_encCtrl);
  m_quantizer.initPicture(m_picHeader, m_entropyEnc, &m_encCtrl);
  m_availBlks.initPicture(m_picHeader);
}

/*void Encoder::xInitLambda() {
  double lambda_sqrt = sqrt(m_encCtrl.lambda);
  double constant = M_PI * log(10) / (sqrt(M_E * log(10))*4);
  Block block_R = Block(m_orgBlk.size());
  block_R.correlationBlock(0.6,2 << (8));
  Block transformed = m_transform.transform(block_R,0); // DCT-2 Transform
  double spv = transformed.calcSPV(2 << (8));
  spv = 1 / sqrt(spv);
  m_lambda_pre = constant * spv * 1/ m_orgBlk.size().h * lambda_sqrt;
  m_lambda_pre = m_lambda_pre * 5;
  // 1. sqrt old Lambda
  // 2. calculate Factor 2 * pi / ...
  // 3. calculate correlation Matrix Block.correlationBlock(corr,scaling)
  // 4. fwdTransform DCT-2
  // 5. Sum of Product of Variances SPV Block.calcSPV
}*/
void Encoder::xInitLambda() {
  double constant = M_PI * log(10) / (sqrt(M_E * log(10))*4);
  double inv_blocksize_sqaured = 1 / (m_orgBlk.size().h * m_orgBlk.size().h);
  m_lambda_pre = constant * inv_blocksize_sqaured;
  // 1. sqrt old Lambda
  // 2. calculate Factor 2 * pi / ...
  // 3. calculate correlation Matrix Block.correlationBlock(corr,scaling)
  // 4. fwdTransform DCT-2
  // 5. Sum of Product of Variances SPV Block.calcSPV
}
size_t Encoder::xFinishPicture() {
  //----- uninit -----
  m_quantizer.uninit();
  m_transform.uninit();
  m_prediction.uninit();
  m_gradient.uninit();
  m_entropyEnc.finishPicture();
  return m_byteStream.uninit();
}


void Encoder::xEncodeQtBlock(const Pos &_pos, const int _depth) {
  if (_depth) {
    const int d = _depth - 1;
    for (int y = 0; y < 2; y++)
      for (int x = 0; x < 2; x++) {
        const int posx = _pos.x + x * (m_picHeader.blkSize().w << d);
        const int posy = _pos.y + y * (m_picHeader.blkSize().h << d);
        xEncodeQtBlock(Pos(posx, posy), d);
      }
  } else if (_pos < m_picHeader.frmSize()) {
    if (!m_encCtrl.training) {
      xEncodeBlock(_pos);
    } else {
      switch (m_encCtrl.pruning) {
        case 1:
          xTrainCosts(_pos);
          break;
        case 2:
          xTrainBlock(_pos);
          break;
        case 3:
          xTrainCosts(_pos);
          break;
        case 4:
          xTrainBlock(_pos);
          break;
        case 5:
          xTestHadamardBlock(_pos);
          break;
        case 6:
          xTestTopNRecall(_pos);
          break;
        default:
          ERROR("this TrainMode is unkown")
      }
    }
  }
}


void Encoder::xEncodeBlock(const Pos &_pos) {
  const Block orgBlk = m_orgPic(_pos, m_picHeader.blkSize());
  Block recBlk = m_recPic(_pos, m_picHeader.blkSize());

  //----- prepare -----
  m_orgBlk = orgBlk;

  //----- mode decision -----
  m_prediction.initPred(_pos);
  if (m_encCtrl.pruning == 3 || m_encCtrl.pruning == 4 || m_encCtrl.pruning == 5) {
    m_gradient.initGradient(_pos);
  }
  std::array<int, 67> modes = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33,
                               34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66};
  xPrunePredModes(_pos, modes);
  xRDO(_pos, modes);
  //----- save block info in csv of best selection -----------
  if (m_encCtrl.verbose) {
    xSaveBlockInfo(_pos, m_modeBest->predId, m_modeBest->transId);
  }

  //----- actual coding and reconstruction -----
  m_entropyEnc.writeBlock(_pos, m_modeBest->qIdx, m_modeBest->predId, m_modeBest->transId);
  recBlk = m_modeBest->recBlk;

  m_availBlks.setAvailable(_pos, m_picHeader.blkSize());
  m_availBlks.setIPredMode(_pos, m_picHeader.blkSize(), m_modeBest->predId);
}

void Encoder::xTrainCosts(const Pos &_pos) {
  const Block orgBlk = m_orgPic(_pos, m_picHeader.blkSize());
  Block recBlk = m_recPic(_pos, m_picHeader.blkSize());

  //----- prepare -----
  m_orgBlk = orgBlk;

  //----- mode decision -----
  m_prediction.initPred(_pos);
  m_gradient.initGradient(_pos);
  // --- SATD / RDO cost calculation ---
  auto initCost = xResetModeDecision();
  int minTrId = sm_extraTestCbf0 ? -1 : 0;
  std::array<int64_t, 67> distRDO;
  std::array<double, 67> distSATD;
  std::array<double, 67> rateRDO;
  std::array<double, 67> rateSATD;
  for (int pid = 0; pid < 67; pid++) {
    m_prdBlk = m_prediction.predBlock(pid);
    m_orgRes = m_orgBlk;
    m_orgRes -= m_prdBlk;
    const int tid = minTrId; // DCT-II
    xTrainCostsRDO(_pos, pid, tid, distRDO, rateRDO);
    Block empty(m_prdBlk.size());
    ::memset(empty.data(), 0, empty.size().numSamples() * sizeof(int32_t));
    Block transformed = m_transform.hada_transform(m_orgRes); // tid=5 : Hadamard Transform

    //----- distortion estimation -----
    if (m_encCtrl.pruning == 1) {
      double dist = transformed.calcSAD(empty);
      distSATD[pid] = dist;
    } else if (m_encCtrl.pruning == 3) {
      double dist = transformed.calcModifiedSAD(empty, w_matrix_table[m_encCtrl.qp]);
      distSATD[pid] = dist;
    }

    //----- rate estimation ----
    const double rate = m_entropyEnc.estPrIdx(_pos, pid);
    rateSATD[pid] = rate;
  }
  if (initCost == m_modeBest->rdCost) {
    ERROR("No mode chosen in mode decision.");
  }

  //----- caclulates cost array for binary saving ------
  std::array<double, 67> costRDO;
  for (int pid = 0; pid < 67; pid++) {
    costRDO[pid] = distRDO[pid] + rateRDO[pid];
  }
  //---- save training info in binary ------------
  xSaveTrainCostInfoBin(m_encCtrl.path, _pos, m_encCtrl.qp, m_encCtrl.lambda, costRDO, distSATD, rateSATD);

  //----- save training info in csv of best selection -----------
  //xSaveTrainCostInfo(m_encCtrl.path, _pos, m_encCtrl.qp, m_encCtrl.lambda, distRDO, rateRDO, distSATD, rateSATD);

  //----- actual coding and reconstruction -----
  m_entropyEnc.writeBlock(_pos, m_modeBest->qIdx, m_modeBest->predId, m_modeBest->transId);
  recBlk = m_modeBest->recBlk;

  m_availBlks.setAvailable(_pos, m_picHeader.blkSize());
  m_availBlks.setIPredMode(_pos, m_picHeader.blkSize(), m_modeBest->predId);
}
void Encoder::xTrainBlock(const Pos &_pos) {
  const Block orgBlk = m_orgPic(_pos, m_picHeader.blkSize());
  Block recBlk = m_recPic(_pos, m_picHeader.blkSize());

  //----- prepare -----
  m_orgBlk = orgBlk;
  double lambda_had = 2 * sqrt(m_encCtrl.lambda);
  //----- mode decision -----
  m_prediction.initPred(_pos);
  m_gradient.initGradient(_pos);
  // --- SATD / RDO cost calculation ---
  auto initCost = xResetModeDecision();
  int minTrId = sm_extraTestCbf0 ? -1 : 0;
  std::array<int64_t, 67> distRDO;
  std::array<double, 67> rateRDO;

  // Pseudo Randomization
  std::mt19937 rng(static_cast<unsigned>(_pos.x * 73856093u ^ _pos.y * 19349663u ^ m_encCtrl.qp));
  std::uniform_int_distribution<int> dist(0, 66);
  int pid = dist(rng);
  m_prdBlk = m_prediction.predBlock(pid);
  m_orgRes = m_orgBlk;
  m_orgRes -= m_prdBlk;
  const int tid = minTrId; // DCT-II
  xTrainCostsRDO(_pos, pid, tid, distRDO, rateRDO);
  Block empty(m_prdBlk.size());
  ::memset(empty.data(), 0, empty.size().numSamples() * sizeof(int32_t));
  Block transformed(m_prdBlk.size() );
  if (m_encCtrl.pruning == 4) {
    transformed = m_transform.fast_hada_sequency_transform(m_orgRes); // tid=5 : Hadamard Transform
  }else {
    transformed = m_transform.hada_transform(m_orgRes);
  }

  // Rate Estimation
  double rate = m_entropyEnc.estBlock(transformed, minTrId);
  //---- save training info in csv ----
  double costs = double((distRDO[pid] << m_distShift) / m_distScale) + lambda_had * rate; // Shift distRDO into normal range again, also converts to double
  xSaveTrainBlockInfo(m_encCtrl.path, _pos, pid, m_encCtrl.qp, transformed, costs);

  if (initCost == m_modeBest->rdCost) {
    ERROR("No mode chosen in random selection.");
  }

  //----- actual coding and reconstruction -----
  m_entropyEnc.writeBlock(_pos, m_modeBest->qIdx, m_modeBest->predId, m_modeBest->transId);
  recBlk = m_modeBest->recBlk;

  m_availBlks.setAvailable(_pos, m_picHeader.blkSize());
  m_availBlks.setIPredMode(_pos, m_picHeader.blkSize(), m_modeBest->predId);
}

void Encoder::xTestHadamardBlock(const Pos &_pos) {
    const Block orgBlk = m_orgPic(_pos, m_picHeader.blkSize());
    Block recBlk = m_recPic(_pos, m_picHeader.blkSize());

    //----- prepare -----
    m_orgBlk = orgBlk;
    double lambda_had = 2 * sqrt(m_encCtrl.lambda);
    //----- mode decision -----
    m_prediction.initPred(_pos);
    m_gradient.initGradient(_pos);
    // --- SATD / RDO cost calculation ---
    auto initCost = xResetModeDecision();
    int minTrId = sm_extraTestCbf0 ? -1 : 0;
    std::array<int64_t, 67> distRDO;
    std::array<double, 67> rateRDO;

    // Pseudo Randomization
    std::mt19937 rng(static_cast<unsigned>(_pos.x * 73856093u ^ _pos.y * 19349663u ^ m_encCtrl.qp));
    std::uniform_int_distribution<int> dist(0, 66);
    int pid = dist(rng);
    m_prdBlk = m_prediction.predBlock(pid);
    m_orgRes = m_orgBlk;
    m_orgRes -= m_prdBlk;
    const int tid = minTrId; // DCT-II
    xTrainCostsRDO(_pos, pid, tid, distRDO, rateRDO);
    Block empty(m_prdBlk.size());
    ::memset(empty.data(), 0, empty.size().numSamples() * sizeof(int32_t));
    Block transformed = m_transform.hada_transform(m_orgRes); // tid=5 : Hadamard Transform
    Block transformed2 = m_transform.dct2_transform(m_orgRes);
    Block transformed3 = m_transform.fast_hada_sequency_transform(m_orgRes);
    // Rate Estimation
    double rate = m_entropyEnc.estBlock(transformed, minTrId);
    //---- save training info in csv ----
    double costs = double((distRDO[pid] << m_distShift) / m_distScale) + lambda_had * rate; // Shift distRDO into normal range again, also converts to double
    xSaveTrainBlockInfo(m_encCtrl.path, _pos, pid, m_encCtrl.qp, transformed, costs);
    xSaveTrainBlockInfo(m_encCtrl.path, _pos, pid, m_encCtrl.qp, transformed2, costs);
    //xSaveTrainBlockInfo(m_encCtrl.path, _pos, pid, m_encCtrl.qp, transformed3, costs);

    if (initCost == m_modeBest->rdCost) {
      ERROR("No mode chosen in random selection.");
    }

    //----- actual coding and reconstruction -----
    m_entropyEnc.writeBlock(_pos, m_modeBest->qIdx, m_modeBest->predId, m_modeBest->transId);
    recBlk = m_modeBest->recBlk;

    m_availBlks.setAvailable(_pos, m_picHeader.blkSize());
    m_availBlks.setIPredMode(_pos, m_picHeader.blkSize(), m_modeBest->predId);
}

void Encoder::xTestTopNRecall(const Pos &_pos) {
  const Block orgBlk = m_orgPic(_pos, m_picHeader.blkSize());
  Block recBlk = m_recPic(_pos, m_picHeader.blkSize());

  //----- prepare -----
  m_orgBlk = orgBlk;

  //----- mode decision -----
  m_prediction.initPred(_pos);
  std::array<int, 67> allmodes = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33,
                             34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66};
  std::array<int, 67> modes1 = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33,
                               34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66};
  std::array<int, 67> modes2 = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33,
                             34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66};
  xSATDMethod(allmodes,_pos,67,true,true,false);
  xSATDMethod(modes1, _pos, m_numModes, true, true,false);
  xSATDMethod(modes2, _pos, m_numModes, true, false,false);
  xRDO(_pos,allmodes);
  int optimal_mode = m_modeBest->predId;
  xRDO(_pos,modes1);
  int best_hada = m_modeBest->predId;
  xRDO(_pos,modes2);
  int best_dct = m_modeBest->predId;

  //----- save recall info --------
  xSaveTrainRecallInfo(m_encCtrl.path, _pos,m_encCtrl.qp,optimal_mode,best_hada,best_dct);

  //----- actual coding and reconstruction -----
  m_entropyEnc.writeBlock(_pos, m_modeBest->qIdx, m_modeBest->predId, m_modeBest->transId);
  recBlk = m_modeBest->recBlk;

  m_availBlks.setAvailable(_pos, m_picHeader.blkSize());
  m_availBlks.setIPredMode(_pos, m_picHeader.blkSize(), m_modeBest->predId);
}

void Encoder::xPrunePredModes(const Pos &_pos, std::array<int, 67> &modes) {
  int numDirModes = m_numModes - 2; // + : use numDirModes, - : use m_numModes
  switch (m_encCtrl.pruning) {
      // lagrangian-cost (without hadamard) with rate
    case 1:
      xSADMethod(modes, _pos, m_numModes, true);
      break;
      // lagrangian-cost (with hadamard) with rate
    case 2:
      xSATDMethod(modes, _pos, m_numModes, true, true,false);
      break;
      // gradient-based (SOBEL)
    case 3:
      if (m_numModes >= 1) {
        modes[0] = -1;
      }
      if (m_numModes >= 2) {
        modes[1] = -1;
      }
      if (m_numModes >= 3) {
        xGradientMethod(modes, true, false, numDirModes);
      }
      break;
      // gradient-based (PREWITT)
    case 4:
      if (m_numModes >= 1) {
        modes[0] = -1;
      }
      if (m_numModes >= 2) {
        modes[1] = -1;
      }
      if (m_numModes >= 3) {
        xGradientMethod(modes, false, false, numDirModes);
      }
      break;
      // gradient-based (EV + SOBEL)
    case 5:
      if (m_numModes >= 1) {
        modes[0] = -1;
      }
      if (m_numModes >= 2) {
        modes[1] = -1;
      }
      if (m_numModes >= 3) {
        xGradientMethod(modes, true, true, numDirModes);
      }
      break;
      // most popular Modes selection
    case 6:
      xPopMethod(modes);
      break;
      // lagrangian-cost (without hadamard) without Rate
    case 7:
      xSADMethod(modes, _pos, m_numModes, false);
      break;
      // lagrangian-cost (with hadamard) without Rate
    case 8:
      xSATDMethod(modes, _pos, m_numModes, false, true,false);
      break;
      // mixed Method of SATD and Gradiant SOBEL based on qp value
    case 9:
      if (m_encCtrl.qp <= 32) {
        xSATDMethod(modes, _pos, m_numModes, true,true,false);
      } else {
        xSADMethod(modes, _pos, m_numModes, true);
      }
      break;
      // Learned Cost adjustment + SATD
    case 10:
      xSATDMethodLearnedCost(modes, _pos, m_numModes, m_encCtrl.qp, 1, false,false);
      break;
      // Learned Lambda adjustment + SATD
    case 11:
      xSATDMethodLearnedCost(modes, _pos, m_numModes, m_encCtrl.qp, 2, false,false);
      break;
      // Paper-based Lambda adjustment
    case 12:
      xSATDMethodLearnedCost(modes,_pos,m_numModes, m_encCtrl.qp, 3, false,false);
      break;
      // Learned Matrix Adjustment
    case 13:
      xSATDMethodLearnedCost(modes, _pos, m_numModes, m_encCtrl.qp, 0, true,false);
      break;
      // DCT-2 Method
    case 14:
      xSATDMethod(modes, _pos, m_numModes, true, false,false);
      break;
      // Default Method
    case 15:
      xSATDMethodLearnedCost(modes,_pos,m_numModes,m_encCtrl.qp,0,true,true);
      break;
    case 16:
      xSATDMethod(modes, _pos, m_numModes, true,true,true);
      break;
    case 0:
      if (m_numModes >= 1) {
        modes[0] = -1;
      }
      if (m_numModes >= 2) {
        modes[1] = -1;
      }
      if (m_numModes >= 3) {
        xDefaultMethod(modes, numDirModes);
      }
      break;
    default:
      if (m_numModes >= 1) {
        modes[0] = -1;
      }
      if (m_numModes >= 2) {
        modes[1] = -1;
      }
      if (m_numModes >= 3) {
        xDefaultMethod(modes, numDirModes);
      }
      std::cout << "Default triggered, m_pruning not defined" << std::endl;
      break;
  }
}

void Encoder::xGradientMethod(std::array<int, 67> &modes, const bool useSobel, const bool useEVangle, int topX) {
  m_gradient.calculateAllGradients(useSobel, useEVangle);
  const std::array<int, 65> &hist = m_gradient.getHistogram();
  // hist[i] gives most popular gradient mode, selects this mode (=-1)
  for (int i = 0; i < topX; i++) {
    modes[hist[i] + 2] = -1;
  }
}

void Encoder::xSATDMethod(std::array<int, 67> &modes, const Pos &_pos, int topX, const bool useRate, const bool useHada,const bool useordHada) {
  double lambda_had = 2 * sqrt(m_encCtrl.lambda);
  std::vector<std::pair<double, int>> costs; // {cost, mode}
  costs.reserve(67);
  // calculates pairs of (cost,mode)
  for (int pid = 0; pid < 67; ++pid) {
    //----- Hadamard Transformation-----
    Block predBlk = m_prediction.predBlock(pid);
    Block refBlk = m_orgBlk;
    refBlk -= predBlk;
    Block empty(predBlk.size());
    ::memset(empty.data(), 0, empty.size().numSamples() * sizeof(int32_t));
    Block transformed(refBlk.size());
    if (useHada) {
      //transformed = m_transform.hada_transform(refBlk); // tid=5 : Hadamard Transform
      if (useordHada) {
        transformed = m_transform.fast_hada_sequency_transform(refBlk);
      }else {
        transformed = m_transform.fast_hada_transform(refBlk);
      }
    } else {
      transformed = m_transform.dct2_transform(refBlk);
    }
    //----- distortion estimation -----
    double dist = transformed.calcSAD(empty);
    //----- rate estimation -----
    const double rate = m_entropyEnc.estPrIdx(_pos, pid);
    //----- lagrangian cost -----
    double cost;
    if (useRate) {
      cost = dist + lambda_had * rate;
    } else {
      cost = dist;
    }
    costs.emplace_back(cost, pid);
  }
  // sortes topX modes
  std::ranges::partial_sort(costs, costs.begin() + topX);

  for (size_t i = 0; i < std::min<size_t>(topX, costs.size()); ++i) {
    const auto &[sad, mode] = costs[i];
    modes[mode] = -1;
  }
}

void Encoder::xSATDMethodLearnedCost(std::array<int, 67> &modes, const Pos &_pos, int topX, int qp, const int lMode, const bool useMatrixMod, const bool useordHada) {
  double lambda_had = sqrt(m_encCtrl.lambda);
  std::vector<std::pair<double, int>> costs; // {cost, mode}
  costs.reserve(67);
  // calculates pairs of (cost,mode)
  for (int pid = 0; pid < 67; ++pid) {
    //----- Hadamard Transformation-----
    Block predBlk = m_prediction.predBlock(pid);
    Block refBlk = m_orgBlk;
    refBlk -= predBlk;
    Block empty(predBlk.size());
    ::memset(empty.data(), 0, empty.size().numSamples() * sizeof(int32_t));
    Block transformed(predBlk.size());
    if (useordHada) {
      transformed = m_transform.fast_hada_sequency_transform(refBlk);
    }else {
      transformed = m_transform.hada_transform(refBlk); // tid=5 : Hadamard Transform
    }
    //----- distortion estimation -----
    double dist;
    if (!useMatrixMod) {
      dist = transformed.calcSAD(empty);
    } else {
      if (useordHada) {
        dist = transformed.calcModifiedSAD(empty, w_matrix_ord_table[qp]);
      }else {
        dist = transformed.calcModifiedSAD(empty, w_matrix_table[qp]);
      }
    }
    //----- rate estimation -----
    const double rate = m_entropyEnc.estPrIdx(_pos, pid);
    //----- lagrangian cost -----
    double cost;
    int64_t mad;
    switch (lMode) {
      case 0: // normal cost
        cost = dist + 2 * lambda_had * rate;
        break;
      case 1: // adjusted cost
        cost = dist + 2 * lambda_had * rate;
        cost = w_single_table[qp][pid] * cost + b_single_table[qp][pid];
        break;
      case 2: // adjusted lambda
        cost = dist + w_lambda_table[qp][pid] * lambda_had * rate;
        break;
      case 3: // adjusted lambda from paper
        mad = refBlk.calcMAD();
        cost = dist + (m_lambda_pre * (dist / mad) *lambda_had) * rate;
        std::cout << "Lambda_pre: " << lambda_had << ", SATD/MAD: " << dist/mad << std::endl;
        //cost1 = (cost - dist) / rate;
        //cost2 = lambda_had;
        //std::cout << "cost1: " << cost1 << ", cost2: " << cost2 << std::endl;
        break;
      default:
        cost = dist + 2 * lambda_had * rate;
        std::cout << "No lmode specified, estimated cost without weigths, UNWANTED BEHAVIOR" << std::endl;
        break;
    }
    costs.emplace_back(cost, pid);
  }
  // sortes topX modes
  std::ranges::partial_sort(costs, costs.begin() + topX);

  for (size_t i = 0; i < std::min<size_t>(topX, costs.size()); ++i) {
    const auto &[sad, mode] = costs[i];
    modes[mode] = -1;
  }
}

void Encoder::xSADMethod(std::array<int, 67> &modes, const Pos &_pos, int topX, const bool useRate) {
  double lambda_had = 2 * sqrt(m_encCtrl.lambda);
  std::vector<std::pair<double, int>> costs; // {cost, mode}
  costs.reserve(67);
  // calculates pairs of (cost,mode)
  for (int pid = 0; pid < 67; ++pid) {
    //----- Hadamard Transformation-----
    Block predBlk = m_prediction.predBlock(pid);
    Block refBlk = m_orgBlk;
    refBlk -= predBlk;
    Block empty(predBlk.size());
    ::memset(empty.data(), 0, empty.size().numSamples() * sizeof(int32_t));
    //----- distortion estimation -----
    double dist = refBlk.calcSAD(empty);
    //----- rate estimation -----
    const double rate = m_entropyEnc.estPrIdx(_pos, pid);
    //----- lagrangian cost -----
    double cost;
    if (useRate) {
      cost = dist + lambda_had * rate;
    } else {
      cost = dist;
    }
    costs.emplace_back(cost, pid);
  }
  // sortes topX modes
  std::ranges::partial_sort(costs, costs.begin() + topX);

  for (size_t i = 0; i < std::min<size_t>(topX, costs.size()); ++i) {
    const auto &[sad, mode] = costs[i];
    modes[mode] = -1;
  }
}

void Encoder::xPopMethod(std::array<int, 67> &modes) {
  std::array<int, 67> popular_modes = {0, 1,  50, 18, 19, 22, 23, 20, 17, 21, 2,  16, 66, 24, 3,  33, 4,  65, 35, 63, 25, 26, 5, 34, 15, 64, 44, 11, 28, 57, 14, 10, 13, 59,
                                       6, 36, 32, 62, 27, 49, 51, 48, 58, 31, 30, 61, 52, 56, 37, 45, 46, 53, 7,  60, 41, 8,  9, 29, 55, 39, 47, 12, 40, 42, 43, 38, 54};
  for (int i = 0; i < m_numModes; ++i) {
    modes[popular_modes[i]] = -1;
  }
}

void Encoder::xDefaultMethod(std::array<int, 67> &modes, int numDirModes) {
  switch (numDirModes) {
    case 1:
      modes[50] = -1;
      break;
    case 2:
      modes[50] = -1;
      modes[18] = -1;
      break;
    case 3:
      modes[18] = -1;
      modes[50] = -1;
      modes[34] = -1;
      break;
    case 4:
      modes[18] = -1;
      modes[50] = -1;
      modes[34] = -1;
      modes[2] = -1;
      break;
    default:
      std::array<int, 67> tmp_modes = {2, 18, 34, 50, 66};
      int tmpNumModes = numDirModes - 5;
      int u = 2; // actually 0 but for triggering u == len
      int z = 1;
      int v1, v2 = 0;
      int len = 2; // actually 4 but for triggering u == len
      while ((tmpNumModes > 0)) {
        if (u == len) {
          len = len * 2;
          if (tmpNumModes < len) {
            break;
          }
          std::sort(tmp_modes.begin(), tmp_modes.end(), [](int a, int b) {
            if (a == 0)
              return false;
            if (b == 0)
              return true;
            return a < b;
          });
          u = 0;
          z = 1;
        }
        v1 = tmp_modes[u];
        v2 = tmp_modes[z];
        tmp_modes[66 - u] = (v1 + v2) / 2;
        tmpNumModes -= 1;
        u += 1;
        z += 1;
      }
      std::sort(tmp_modes.begin(), tmp_modes.end(), [](int a, int b) {
        if (a == 0)
          return false;
        if (b == 0)
          return true;
        return a < b;
      });
      for (int i = 0; i < numDirModes; ++i) {
        if (tmp_modes[i] != 0) {
          modes[tmp_modes[i]] = -1;
        }
      }
      break;
  }
}

void Encoder::xRDO(const Pos &_pos, std::array<int, 67> &modes) {
  auto initCost = xResetModeDecision();
  int minTrId = sm_extraTestCbf0 ? -1 : 0;

  for (int pid = 0; pid < 67; pid++) {
    // if Prediction Mode in the list of modes
    if (modes[pid] != -1) {
      continue;
    }
    m_prdBlk = m_prediction.predBlock(pid);
    m_orgRes = m_orgBlk;
    m_orgRes -= m_prdBlk;
    for (int tid = minTrId; tid < 5; tid++) {
      xTestMode(_pos, pid, tid);
    }
    // xTestMode(_pos, pid, minTrId);
  }
  if (initCost == m_modeBest->rdCost) {
    ERROR("No mode chosen in mode decision.");
  }
}

int64_t Encoder::xResetModeDecision() { return m_modeBest->reset(); }


void Encoder::xTestMode(const Pos &_pos, const int _pId, const int _tId) {
  if (_tId < 0) {
    //=====  CBF=0 case  =====
    m_modeTest->predId = _pId;
    m_modeTest->transId = 0;

    //----- transform, quantization, reconstruction -----
    m_modeTest->qIdx = 0;
    m_modeTest->recBlk = m_prdBlk;
    m_modeTest->recBlk.bdClip(m_picHeader.bitDepth());
  } else {
    //=====  CBF=1 cases  =====
    m_modeTest->predId = _pId;
    m_modeTest->transId = _tId;
    bool forceCbf1 = sm_extraTestCbf0;
    int32_t trFracBits = sm_trCostInQuant ? m_entropyEnc.estTrIdx(m_modeTest->transId) : 0;

    //----- transform, quantization, reconstruction -----
    m_tmpBlk = m_transform.transform(m_orgRes, m_modeTest->transId);
    m_quantizer.quant(m_tmpBlk, forceCbf1, trFracBits);
    m_modeTest->qIdx = m_tmpBlk;
    m_quantizer.dequant(m_tmpBlk);
    m_modeTest->recBlk = m_transform.invTransform(m_tmpBlk, m_modeTest->transId);
    m_modeTest->recBlk += m_prdBlk;
    m_modeTest->recBlk.bdClip(m_picHeader.bitDepth());
  }

  //----- distortion -----
  m_modeTest->rdCost = m_modeTest->recBlk.calcSSD(m_orgBlk);
  m_modeTest->rdCost = (m_distScale * m_modeTest->rdCost + m_distAdd) >> m_distShift;

  //----- rate estimation -----
  m_entropyEnc.startCounting();
  m_entropyEnc.writeBlock(_pos, m_modeTest->qIdx, m_modeTest->predId, m_modeTest->transId);
  m_modeTest->rdCost += m_entropyEnc.stopCounting();

  //----- decide -----
  if (m_modeTest->rdCost < m_modeBest->rdCost) {
    std::swap(m_modeTest, m_modeBest);
  }
}

void Encoder::xTrainCostsRDO(const Pos &_pos, const int _pId, const int _tId, std::array<int64_t, 67> &dists, std::array<double, 67> &rates) {
  if (_tId < 0) {
    //=====  CBF=0 case  =====
    m_modeTest->predId = _pId;
    m_modeTest->transId = 0;

    //----- transform, quantization, reconstruction -----
    m_modeTest->qIdx = 0;
    m_modeTest->recBlk = m_prdBlk;
    m_modeTest->recBlk.bdClip(m_picHeader.bitDepth());
  } else {
    //=====  CBF=1 cases  =====
    m_modeTest->predId = _pId;
    m_modeTest->transId = _tId;
    bool forceCbf1 = sm_extraTestCbf0;
    int32_t trFracBits = sm_trCostInQuant ? m_entropyEnc.estTrIdx(m_modeTest->transId) : 0;

    //----- transform, quantization, reconstruction -----
    m_tmpBlk = m_transform.transform(m_orgRes, m_modeTest->transId);
    m_quantizer.quant(m_tmpBlk, forceCbf1, trFracBits);
    m_modeTest->qIdx = m_tmpBlk;
    m_quantizer.dequant(m_tmpBlk);
    m_modeTest->recBlk = m_transform.invTransform(m_tmpBlk, m_modeTest->transId);
    m_modeTest->recBlk += m_prdBlk;
    m_modeTest->recBlk.bdClip(m_picHeader.bitDepth());
  }

  //----- distortion -----
  m_modeTest->rdCost = m_modeTest->recBlk.calcSSD(m_orgBlk);
  m_modeTest->rdCost = (m_distScale * m_modeTest->rdCost + m_distAdd) >> m_distShift;
  dists[_pId] = m_modeTest->rdCost;

  //----- rate estimation -----
  m_entropyEnc.startCounting();
  m_entropyEnc.writeBlock(_pos, m_modeTest->qIdx, m_modeTest->predId, m_modeTest->transId);
  rates[_pId] = m_entropyEnc.stopCounting();
  m_modeTest->rdCost += rates[_pId];
  //-----  decide -----
  if (m_modeTest->rdCost < m_modeBest->rdCost) {
    std::swap(m_modeTest, m_modeBest);
  }
}


void Encoder::xSaveBlockInfo(const Pos &_pos, const int _pId, const int _tId) {
  // Open CSV in append mode. Use ofstream (RAII) and write explicit fields.

  std::ofstream file_out("dat/tmp_data.csv", std::ios::app);
  if (!file_out) {
    // If opening fails, do not interrupt encoding — just return.
    return;
  }

  // Write explicit CSV columns: ,pos_x,pos_y,predId,transId,,,\n
  file_out << _pos.x << ',' << _pos.y << ',' << _pId << ',' << _tId << '\n';
}

void Encoder::xSaveTrainCostInfoBin(std::string path, const Pos &_pos, const int qp, const double lamda, const std::array<double, 67> &costRDO,
                                    const std::array<double, 67> &distSATD, const std::array<double, 67> &rateSATD) {
  namespace fs = std::filesystem;

  const fs::path filePath(path);
  std::error_code ec;

  if (!filePath.parent_path().empty()) {
    fs::create_directories(filePath.parent_path(), ec);
    if (ec)
      return;
  }

  std::ofstream out(filePath, std::ios::binary | std::ios::app);
  if (!out.is_open())
    return;

  // Metadata: fixed-width types for Python compatibility.
  const int32_t x = static_cast<int32_t>(_pos.x);
  const int32_t y = static_cast<int32_t>(_pos.y);
  const int32_t q = static_cast<int32_t>(qp);

  out.write(reinterpret_cast<const char *>(&x), sizeof(x));
  out.write(reinterpret_cast<const char *>(&y), sizeof(y));
  out.write(reinterpret_cast<const char *>(&q), sizeof(q));
  out.write(reinterpret_cast<const char *>(&lamda), sizeof(lamda));

  out.write(reinterpret_cast<const char *>(costRDO.data()), sizeof(double) * costRDO.size());

  out.write(reinterpret_cast<const char *>(distSATD.data()), sizeof(double) * distSATD.size());

  out.write(reinterpret_cast<const char *>(rateSATD.data()), sizeof(double) * rateSATD.size());
}

void Encoder::xSaveTrainCostInfo(std::string path, const Pos &_pos, const int qp, const double lamda, const std::array<int64_t, 67> &distRDO, const std::array<double, 67> &rateRDO,
                                 const std::array<double, 67> &distSATD, const std::array<double, 67> &rateSATD) {
  namespace fs = std::filesystem;

  const fs::path filePath(path);
  std::error_code ec;
  if (!filePath.parent_path().empty()) {
    fs::create_directories(filePath.parent_path(), ec);
    if (ec)
      return;
  }

  const bool writeHeader = (!fs::exists(filePath, ec)) || (!ec && fs::file_size(filePath, ec) == 0);
  if (ec) {
    return;
  }

  std::ofstream file_out(filePath, std::ios::app);
  if (!file_out.is_open()) {
    return;
  }

  if (writeHeader) {
    file_out << "pos_x,pos_y,qp,lambda";
    for (int pid = 0; pid < 67; ++pid) {
      file_out << ",rdo_dist_" << pid;
    }
    for (int pid = 0; pid < 67; ++pid) {
      file_out << ",rdo_rate_" << pid;
    }
    for (int pid = 0; pid < 67; ++pid) {
      file_out << ",satd_dist_" << pid;
    }
    for (int pid = 0; pid < 67; ++pid) {
      file_out << ",satd_rate_" << pid;
    }
    file_out << '\n';
    if (!file_out) {
      return;
    }
  }
  file_out << std::setprecision(8);
  file_out << _pos.x << ',' << _pos.y << ',' << qp << ',' << lamda;
  for (int pid = 0; pid < 67; ++pid) {
    file_out << ',' << distRDO[pid];
  }
  for (int pid = 0; pid < 67; ++pid) {
    file_out << ',' << rateRDO[pid];
  }
  for (int pid = 0; pid < 67; ++pid) {
    file_out << ',' << distSATD[pid];
  }
  for (int pid = 0; pid < 67; ++pid) {
    file_out << ',' << rateSATD[pid];
  }
  file_out << '\n';
}

void Encoder::xSaveTrainBlockInfo(std::string path, const Pos &_pos, const int mode, const int qp, const Block &block, const double costs) {
  namespace fs = std::filesystem;

  const fs::path filePath(path);
  std::error_code ec;
  if (!filePath.parent_path().empty()) {
    fs::create_directories(filePath.parent_path(), ec);
    if (ec)
      return;
  }

  const bool writeHeader = (!fs::exists(filePath, ec)) || (!ec && fs::file_size(filePath, ec) == 0);
  if (ec) {
    return;
  }

  std::ofstream file_out(filePath, std::ios::app);
  if (!file_out.is_open()) {
    return;
  }

  if (writeHeader) {
    file_out << "pos_x,pos_y,mode,qp,costs";
    for (int y = 0; y < block.size().h; y++) {
      for (int x = 0; x < block.size().w; x++) {
        file_out << ',' << "block_" << x << "_" << y;
      }
    }
    file_out << '\n';
    if (!file_out) {
      return;
    }
  }
  file_out << std::setprecision(15);
  file_out << _pos.x << ',' << _pos.y << ',' << mode << ',' << qp << ',' << costs;
  for (int y = 0; y < block.size().h; y++) {
    for (int x = 0; x < block.size().w; x++) {
      file_out << ',' << block.data(Pos(x, y))[0];
    }
  }
  file_out << '\n';
}

void Encoder::xSaveTrainRecallInfo(std::string path, const Pos &_pos, const int qp, const int opt, const int opthada, const int optcdt){
    namespace fs = std::filesystem;

    const fs::path filePath(path);
    std::error_code ec;

    if (!filePath.parent_path().empty()) {
      fs::create_directories(filePath.parent_path(), ec);
      if (ec)
        return;
    }

    std::ofstream out(filePath, std::ios::binary | std::ios::app);
    if (!out.is_open())
      return;

    // Metadata: fixed-width types for Python compatibility.
    const int32_t x = static_cast<int32_t>(_pos.x);
    const int32_t y = static_cast<int32_t>(_pos.y);
    const int32_t q = static_cast<int32_t>(qp);
    const int32_t o = static_cast<int32_t>(opt);
    const int32_t ocdt = static_cast<int32_t>(optcdt);
    const int32_t ohada = static_cast<int32_t>(opthada);

    out.write(reinterpret_cast<const char *>(&x), sizeof(x));
    out.write(reinterpret_cast<const char *>(&y), sizeof(y));
    out.write(reinterpret_cast<const char *>(&q), sizeof(q));
    out.write(reinterpret_cast<const char *>(&o), sizeof(o));
    out.write(reinterpret_cast<const char *>(&ocdt), sizeof(ocdt));
    out.write(reinterpret_cast<const char *>(&ohada), sizeof(ohada));
  }
