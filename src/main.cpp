

#include "cfgOptions.h"


int main(int _argc, const char **_argv) {
  CfgOptions cfg;
  if (!cfg.init(_argc, _argv))
    return 1;

  int result = 1;
  switch (cfg.getMode()) {
    case CfgOptions::Mode::ENCODE:
      result = encode(cfg.getEncPars());
      break;
    case CfgOptions::Mode::DECODE:
      result = decode(cfg.getDecPars());
      break;
    case CfgOptions::Mode::PSNR:
      result = psnr(cfg.getSNRPars());
      break;
    case CfgOptions::Mode::RUN:
      result = run(cfg.getRunPars());
      break;
    case CfgOptions::Mode::TEST:
      result = test(cfg.getTestPars());
      break;
    case CfgOptions::Mode::TRAIN:
      result = train(cfg.getTrainPars());
      break;
    default:
      break;
  }
  return result;
}
