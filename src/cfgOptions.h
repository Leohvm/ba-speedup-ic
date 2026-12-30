#pragma once


#include "mainFuncs.h"
#include "progOptions.h"


class CfgOptionsEnc : public CfgParsEnc {
public:
  CfgOptionsEnc();
  bool init(int _argc, const char **_argv);
};


class CfgOptionsDec : public CfgParsDec {
public:
  CfgOptionsDec();
  bool init(int _argc, const char **_argv);
};


class CfgOptionsSNR : public CfgParsSNR {
public:
  CfgOptionsSNR();
  bool init(int _argc, const char **_argv);
};


class CfgOptionsRun : public CfgParsRun {
public:
  CfgOptionsRun();
  bool init(int _argc, const char **_argv);
};


class CfgOptionsTest : public CfgParsTest {
public:
  CfgOptionsTest();
  bool init(int _argc, const char **_argv);
};

class CfgOptionsTrain : public CfgParsTest {
public:
  CfgOptionsTrain();
  bool init(int _argc, const char **_argv);
};


class CfgOptions {
public:
  enum class Mode { INVALID, ENCODE, DECODE, PSNR, RUN, TEST, TRAIN };
  CfgOptions();

  bool init(int _argc, const char **_argv);

  Mode getMode() const { return m_mode; }
  const CfgParsEnc &getEncPars() const { return m_encOptions; }
  const CfgParsDec &getDecPars() const { return m_decOptions; }
  const CfgParsSNR &getSNRPars() const { return m_snrOptions; }
  const CfgParsRun &getRunPars() const { return m_runOptions; }
  const CfgParsTest &getTestPars() const { return m_testOptions; }
  const CfgParsTest &getTrainPars() const { return m_trainOptions; }

private:
  Mode m_mode;
  CfgOptionsEnc m_encOptions;
  CfgOptionsDec m_decOptions;
  CfgOptionsSNR m_snrOptions;
  CfgOptionsRun m_runOptions;
  CfgOptionsTest m_testOptions;
  CfgOptionsTrain m_trainOptions;
};
