
#pragma once

#include "decoder.h"
#include "encoder.h"


struct ImageSpec {
  ImageSpec(const int _bd = 0);
  ImgType type;
  int bd;
  std::string path;
};

struct FrameSpec {
  FrameSpec();
  int first;
  int num;
  int step;
};

std::ostream &operator<<(std::ostream &_os, const ImageSpec &_img);
std::istream &operator>>(std::istream &_is, ImageSpec &_img);
std::ostream &operator<<(std::ostream &_os, const FrameSpec &_frm);
std::istream &operator>>(std::istream &_is, FrameSpec &_frm);


struct CfgParsEncBase : public EncPars {
  CfgParsEncBase();
  bool check() const;
};


struct CfgParsEnc : public CfgParsEncBase {
  CfgParsEnc();
  bool check() const;
  ImgFormat orgFormat() const;
  ImgFormat recFormat() const;
  FrameSpec orgFrames;
  Size orgImageSize;
  ImageSpec orgImageSpec;
  ImageSpec recImageSpec;
  std::string bitstreamPath;
};


struct CfgParsDec {
  CfgParsDec();
  bool check() const;
  ImgFormat decFormat() const;
  std::string bitstreamPath;
  ImageSpec decImageSpec;
};


struct CfgParsSNR {
  CfgParsSNR();
  bool check() const;
  ImgFormat orgFormat() const;
  ImgFormat decFormat() const;
  FrameSpec orgFrames;
  Size imageSize;
  ImageSpec orgImageSpec;
  ImageSpec decImageSpec;
  std::string bitstreamPath;
};


struct CfgParsRun : public CfgParsEncBase {
  CfgParsRun();
  bool check() const;
  ImgFormat orgFormat() const;
  FrameSpec orgFrames;
  Size orgImageSize;
  ImageSpec orgImageSpec;
  int numRuns;
};


struct CfgParsTest : public CfgParsRun {
  CfgParsTest();
  bool check() const;
  int minQP;
  int maxQP;
  int deltaQP;
};


bool encode(const CfgParsEnc &_pars);
bool decode(const CfgParsDec &_pars);
bool psnr(const CfgParsSNR &_pars);
bool writeInfos(int line_index, int numblocks, double encTime, double decTime, double sumPSNR, std::string path);
bool run(const CfgParsRun &_pars);
bool test(const CfgParsTest &_pars);
bool train(const CfgParsTest &_pars);
