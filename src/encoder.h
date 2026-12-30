
#pragma once

#include <array>

#include "block.h"
#include "byteStream.h"
#include "entropyCoding.h"
#include "gradient.h"
#include "image.h"
#include "picHeader.h"
#include "prediction.h"
#include "quantization.h"
#include "transform.h"
#include "weights.h"

#include <limits>
#include <vector>


struct EncPars {
  Size blockSize;
  int bitDepth;
  int qp;
  int qtDepth;
  int trCoeffBitDepth;
  int trCoeffBitDepthEnc;
  int quantMethod;
  double roundingOffset;
  double lambdaScale;
  int numModes;
  bool verbose;
  bool training;
  int pruning;
  std::string path;
  EncPars();
  void check();
};


struct EncControl {
  int trCoeffBitDepthEnc;
  double roundingOffset;
  bool rdoq;
  bool verbose;
  bool training;
  int pruning;
  int qp;
  double lambda;
  std::string path;
  EncControl();
  EncControl(const EncPars &_pars);
};


class Encoder {
private:
  struct EncResult {
    EncResult(const Size &_blkSize) : rdCost(std::numeric_limits<int64_t>::max()), predId(-1), transId(-1), qIdx(_blkSize), recBlk(_blkSize) {}
    int64_t reset() {
      rdCost = std::numeric_limits<int64_t>::max();
      predId = -1;
      transId = -1;
      return rdCost;
    }
    int64_t rdCost;
    int predId;
    int transId;
    Block qIdx;
    Block recBlk;
  };

public:
  Encoder(const EncPars &_pars);
  ~Encoder();

  size_t encodePic(const Image &_img, std::ostream &_os);
  Image getRecPic(const ImgFormat &_fmt) const;

private:
  void xInitPicture(const Image &_img, std::ostream &_os);
  void xInitLambda();
  size_t xFinishPicture();
  void xEncodeQtBlock(const Pos &_pos, const int _depth);
  void xEncodeBlock(const Pos &_pos);
  void xTrainBlock(const Pos &_pos);
  void xTrainCosts(const Pos &_pos);
  void xTestHadamardBlock(const Pos &_pos);
  void xTestTopNRecall(const Pos &_pos);

  void xPrunePredModes(const Pos &_pos, std::array<int, 67> &modes);
  void xGradientMethod(std::array<int, 67> &modes, const bool useSobel, const bool useEVangle, int topX);
  void xSATDMethod(std::array<int, 67> &modes, const Pos &_pos, int topX, const bool useRate, const bool useHada,const bool useordHada);
  void xSATDMethodLearnedCost(std::array<int, 67> &modes, const Pos &_pos, int topX, int qp, const int lMode, const bool useMatrixMod,const bool useordHada);
  void xSADMethod(std::array<int, 67> &modes, const Pos &_pos, int topX, const bool useRate);
  void xPopMethod(std::array<int, 67> &modes);
  void xDefaultMethod(std::array<int, 67> &modes, int numDirModes);
  void xRDO(const Pos &_pos, std::array<int, 67> &modes);

  int64_t xResetModeDecision();
  void xTestMode(const Pos &_pos, const int _pId, const int _tId);
  void xTrainCostsRDO(const Pos &_pos, const int _pId, const int _tId, std::array<int64_t, 67> &dists, std::array<double, 67> &rates);
  static void xSaveBlockInfo(const Pos &_pos, const int _pId, const int _tId);
  static void xSaveTrainCostInfoBin(std::string path, const Pos &_pos, const int qp, const double lamda, const std::array<double, 67> &costRDO,
                                    const std::array<double, 67> &distSATD, const std::array<double, 67> &rateSATD);
  static void xSaveTrainCostInfo(std::string path, const Pos &_pos, const int qp, const double lamda, const std::array<int64_t, 67> &distRDO, const std::array<double, 67> &rateRDO,
                                 const std::array<double, 67> &distSATD, const std::array<double, 67> &rateSATD);
  static void xSaveTrainBlockInfo(std::string path, const Pos &_pos, const int mode, const int qp, const Block &block, const double costs);
  static void xSaveTrainRecallInfo(std::string path, const Pos &_pos, const int qp, const int opt, const int opthada, const int optcdt);
private:
  static const bool sm_extraTestCbf0 = false;
  static const bool sm_trCostInQuant = false;

  const EncControl m_encCtrl;
  PicHeader m_picHeader;
  OByteStream m_byteStream;
  EntropyEncoder m_entropyEnc;
  Prediction m_prediction;
  Gradient m_gradient;
  Transform m_transform;
  Quantizer m_quantizer;
  AvailableBlocks m_availBlks;
  Block m_orgPic;
  Block m_recPic;
  Block m_orgBlk; // original block
  Block m_prdBlk; // prediction block
  Block m_orgRes; // original residual
  Block m_tmpBlk; // !!! only for local temporary usage
  EncResult m_encResBuffer[2];
  EncResult *m_modeTest;
  EncResult *m_modeBest;
  int64_t m_distShift;
  int64_t m_distAdd;
  int64_t m_distScale;
  std::ostream *m_outOrgResData;
  std::ostream *m_outOrgPrdData;
  CtxStates m_tmpCtxStates;
  int64_t m_numModes;
  double m_lambda_pre;
};
