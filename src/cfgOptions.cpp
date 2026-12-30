
#include "cfgOptions.h"


void addEncBaseOptions(CfgParsEncBase &_base, progOptions::Options &_opts) {
  _opts.addOptions()("BlockSize,-bs", _base.blockSize, _base.blockSize,
                     STR("block sizes WxH in samples"
                         "\n[default="
                         << _base.blockSize << "]"))("InternalBitDepth,-bd", _base.bitDepth, _base.bitDepth,
                                                     STR("internal bit depth"
                                                         "\n[default="
                                                         << _base.bitDepth << "]"))("QuantizationMethod,-qm", _base.quantMethod, _base.quantMethod,
                                                                                    STR("quantization method with possible values:"
                                                                                        "\n  0 : standard quantization with rounding offset;"
                                                                                        "\n  1 : rate-distortion optimized quantization;"
                                                                                        "\n  2 : trellis-coded quantization with 4 states;"
                                                                                        "\n  3 : trellis-coded quantization with 8 states."
                                                                                        "\n[default="
                                                                                        << _base.quantMethod << "]"))("RoundingOffset,-ro", _base.roundingOffset, _base.roundingOffset,
                                                                                                                      STR("quantization rounding offset for quantization method 0"
                                                                                                                          "\n[default="
                                                                                                                          << _base.roundingOffset << "]"))("QTDepth,-qt", _base.qtDepth, _base.qtDepth,
                                                                                                                                                           STR("quad-tree depth (for coding order only)"
                                                                                                                                                               "\n[default="
                                                                                                                                                               << _base.qtDepth << "]"))(
      "TCoeffBitDepth,-tbd", _base.trCoeffBitDepth, _base.trCoeffBitDepth,
      STR("bit depth used for transform coefficients and quantization"
          "\nindexes at the decoder side."
          "\n[default="
          << _base.trCoeffBitDepth << "]"))("TCoeffBitDepthEnc,-tbde", _base.trCoeffBitDepthEnc, _base.trCoeffBitDepthEnc,
                                            STR("bit depth used for transform coefficients and quantization"
                                                "\nindexes at the encoder side. A value of zero specifies that"
                                                "\nthe same bit depth as at the decoder side is used."
                                                "\n[default="
                                                << _base.trCoeffBitDepthEnc << "]"))("LambdaScale,-ls", _base.lambdaScale, _base.lambdaScale,
                                                                                     STR("scaling factor for standard Lagrange multiplier"
                                                                                         "\n[default="
                                                                                         << _base.lambdaScale << "]"));
}


CfgOptionsEnc::CfgOptionsEnc() : CfgParsEnc() {}

bool CfgOptionsEnc::init(int _argc, const char **_argv) {
  //----- define program options -----
  bool doHelp = false;
  progOptions::Options opts;
  opts.addOptions()("help", doHelp, false, STR("print this help text"))("ConfigFile,c", progOptions::parseConfigFile, STR("load configuration with specified name"))(
      "Frames,f", orgFrames, orgFrames,
      STR("frames to be encoded as first:num:step or num[:step], with:"
          "\n  first : number of frames to skip at start"
          "\n  num   : number of frames to encode (0:all)"
          "\n  step  : step from on frame to next"
          "\n[default=\""
          << orgFrames << "\"]"))("OrgSize,s", orgImageSize, orgImageSize,
                                  STR("luma size WxH in samples, only for raw data files"
                                      "\n[default="
                                      << orgImageSize << "]"))("OrgFile,o", orgImageSpec, orgImageSpec,
                                                               STR("original data file in form [type[@bd]:]path, with:"
                                                                   "\n  type : pgm (default), yuv400, yuv[420], yuv422, or yuv444"
                                                                   "\n  bd   : bit depth (for yuv types, default = 8)"
                                                                   "\n  path : path to data file"
                                                                   "\n[default=\""
                                                                   << orgImageSpec << "\"]"))("RecFile,r", recImageSpec, recImageSpec,
                                                                                              STR("reconstructed data file in form [type[@bd]:]path, with:"
                                                                                                  "\n  type : pgm (default), yuv400, yuv[420], yuv422, or yuv444"
                                                                                                  "\n  bd   : bit depth (default = 8)"
                                                                                                  "\n  path : path to data file"
                                                                                                  "\n[optional, default=\""
                                                                                                  << recImageSpec << "\"]"))("Bitstream,b", bitstreamPath, bitstreamPath,
                                                                                                                             STR("bitstream path"
                                                                                                                                 "\n[default=\""
                                                                                                                                 << bitstreamPath << "\"]"))("QP,-qp", qp, qp,
                                                                                                                                                             STR("quantization parameter"
                                                                                                                                                                 "\n[default="
                                                                                                                                                                 << qp << "]"));
  addEncBaseOptions(*this, opts);

  //===== parse command line / configuration file options =====
  progOptions::setDefaults(opts);
  progOptions::ErrorReporter err(std::cerr);
  try {
    std::list<const char *> unhandledArgs = progOptions::scanArgv(opts, _argc, _argv, err);
    for (std::list<const char *>::iterator it = unhandledArgs.begin(); it != unhandledArgs.end(); it++) {
      std::cerr << "ERROR: Unhandled argument: '" << *it << "\n";
    }
    if (!unhandledArgs.empty())
      return false;
  } catch (progOptions::ParseFailure &e) {
    std::cerr << "ERROR: Error while parsing option \"" << e.arg << "\" with argument \"" << e.val << "\".\n";
    return false;
  }
  if (err.is_errored) {
    return false;
  }

  //===== print help =====
  if (_argc == 1 || doHelp) {
    std::cout << std::endl << "usage (encoding):" << std::endl << "-----------------" << std::endl << "  " << _argv[0] << "  [options]" << std::endl << std::endl;
    progOptions::doHelp(std::cout, opts, 120);
    exit(0);
  }

  //===== check parameters =====
  if (CfgParsEnc::check()) {
    return false;
  }
  return true;
}


CfgOptionsDec::CfgOptionsDec() : CfgParsDec() {}

bool CfgOptionsDec::init(int _argc, const char **_argv) {
  //----- define program options -----
  bool doHelp = false;
  progOptions::Options opts;
  opts.addOptions()("help", doHelp, false, STR("print this help text"))("ConfigFile,c", progOptions::parseConfigFile, STR("load configuration with specified name"))(
      "Bitstream,b", bitstreamPath, bitstreamPath,
      STR("bitstream path"
          "\n[default=\""
          << bitstreamPath << "\"]"))("DecFile,d", decImageSpec, decImageSpec,
                                      STR("decoded data file in form [type[@bd]:]path, with:"
                                          "\n  type : pgm (default), yuv400, yuv[420], yuv422, or yuv444"
                                          "\n  bd   : bit depth (default = 8)"
                                          "\n  path : path to data file"
                                          "\n[optional, default=\""
                                          << decImageSpec << "\"]"));

  //===== parse command line / configuration file options =====
  progOptions::setDefaults(opts);
  progOptions::ErrorReporter err(std::cerr);
  try {
    std::list<const char *> unhandledArgs = progOptions::scanArgv(opts, _argc, _argv, err);
    for (std::list<const char *>::iterator it = unhandledArgs.begin(); it != unhandledArgs.end(); it++) {
      std::cerr << "ERROR: Unhandled argument: '" << *it << "\n";
    }
    if (!unhandledArgs.empty())
      return false;
  } catch (progOptions::ParseFailure &e) {
    std::cerr << "ERROR: Error while parsing option \"" << e.arg << "\" with argument \"" << e.val << "\".\n";
    return false;
  }
  if (err.is_errored) {
    return false;
  }

  //===== print help =====
  if (_argc == 1 || doHelp) {
    std::cout << std::endl << "usage (decoding):" << std::endl << "-----------------" << std::endl << "  " << _argv[0] << "  [options]" << std::endl << std::endl;
    progOptions::doHelp(std::cout, opts, 120);
    exit(0);
  }

  //===== check parameters =====
  if (CfgParsDec::check()) {
    return false;
  }
  return true;
}


CfgOptionsSNR::CfgOptionsSNR() : CfgParsSNR() {}

bool CfgOptionsSNR::init(int _argc, const char **_argv) {
  //----- define program options -----
  bool doHelp = false;
  progOptions::Options opts;
  opts.addOptions()("help", doHelp, false, STR("print this help text"))("ConfigFile,c", progOptions::parseConfigFile, STR("load configuration with specified name"))(
      "Frames,f", orgFrames, orgFrames,
      STR("original frames to be read as first:num:step or num[:step], with:"
          "\n  first : number of frames to skip at start"
          "\n  num   : number of frames to read (0:all)"
          "\n  step  : step from on frame to next"
          "\n[default=\""
          << orgFrames << "\"]"))("Size,s", imageSize, imageSize,
                                  STR("luma size WxH in samples, only for raw data file(s)"
                                      "\n[default="
                                      << imageSize << "]"))("OrgFile,o", orgImageSpec, orgImageSpec,
                                                            STR("original data file in form [type[@bd]:]path, with:"
                                                                "\n  type : pgm (default), yuv400, yuv[420], yuv422, or yuv444"
                                                                "\n  bd   : bit depth (for yuv types, default = 8);"
                                                                "\n  path : path to data file"
                                                                "\n[default=\""
                                                                << orgImageSpec << "\"]"))("DecFile,d", decImageSpec, decImageSpec,
                                                                                           STR("decoded data file in form [type[@bd]:]path, with:"
                                                                                               "\n  type : pgm (default), yuv400, yuv[420], yuv422, or yuv444"
                                                                                               "\n  bd   : bit depth (for yuv types, default = 8)"
                                                                                               "\n  path : path to data file"
                                                                                               "\n[default=\""
                                                                                               << decImageSpec << "\"]"))("Bitstream,b", bitstreamPath, bitstreamPath,
                                                                                                                          STR("bitstream path"
                                                                                                                              "\n[optional, default=\""
                                                                                                                              << bitstreamPath << "\"]"));

  //===== parse command line / configuration file options =====
  progOptions::setDefaults(opts);
  progOptions::ErrorReporter err(std::cerr);
  try {
    std::list<const char *> unhandledArgs = progOptions::scanArgv(opts, _argc, _argv, err);
    for (std::list<const char *>::iterator it = unhandledArgs.begin(); it != unhandledArgs.end(); it++) {
      std::cerr << "ERROR: Unhandled argument: '" << *it << "\n";
    }
    if (!unhandledArgs.empty())
      return false;
  } catch (progOptions::ParseFailure &e) {
    std::cerr << "ERROR: Error while parsing option \"" << e.arg << "\" with argument \"" << e.val << "\".\n";
    return false;
  }
  if (err.is_errored) {
    return false;
  }

  //===== print help =====
  if (_argc == 1 || doHelp) {
    std::cout << std::endl << "usage (compare):" << std::endl << "----------------" << std::endl << "  " << _argv[0] << "  [options]" << std::endl << std::endl;
    progOptions::doHelp(std::cout, opts, 120);
    exit(0);
  }

  //===== check parameters =====
  if (CfgParsSNR::check()) {
    return false;
  }
  return true;
}


CfgOptionsRun::CfgOptionsRun() : CfgParsRun() {}

bool CfgOptionsRun::init(int _argc, const char **_argv) {
  //----- define program options -----
  bool doHelp = false;
  progOptions::Options opts;
  opts.addOptions()("help", doHelp, false, STR("print this help text"))("ConfigFile,c", progOptions::parseConfigFile, STR("load configuration with specified name"))(
      "Frames,f", orgFrames, orgFrames,
      STR("frames to be encoded as first:num:step or num[:step], with:"
          "\n  first : number of frames to skip at start"
          "\n  num   : number of frames to encode (0:all)"
          "\n  step  : step from on frame to next"
          "\n[default=\""
          << orgFrames << "\"]"))("OrgSize,s", orgImageSize, orgImageSize,
                                  STR("luma size WxH in samples, only for raw data files"
                                      "\n[default="
                                      << orgImageSize << "]"))("OrgFile,o", orgImageSpec, orgImageSpec,
                                                               STR("original data file in form [type[@bd]:]path, with:"
                                                                   "\n  type : pgm (default), yuv400, yuv[420], yuv422, or yuv444"
                                                                   "\n  bd   : bit depth (for yuv types, default = 8)"
                                                                   "\n  path : path to data file"
                                                                   "\n[default=\""
                                                                   << orgImageSpec << "\"]"))("QP,-qp", qp, qp,
                                                                                              STR("quantization parameter"
                                                                                                  "\n[default="
                                                                                                  << qp << "]"))("NumberRuns,-numRuns", numRuns, numRuns,
                                                                                                                 STR("#number of Encoding Runs "
                                                                                                                     "\n[default="
                                                                                                                     << numRuns << "]"));
  addEncBaseOptions(*this, opts);

  //===== parse command line / configuration file options =====
  progOptions::setDefaults(opts);
  progOptions::ErrorReporter err(std::cerr);
  try {
    std::list<const char *> unhandledArgs = progOptions::scanArgv(opts, _argc, _argv, err);
    for (std::list<const char *>::iterator it = unhandledArgs.begin(); it != unhandledArgs.end(); it++) {
      std::cerr << "ERROR: Unhandled argument: '" << *it << "\n";
    }
    if (!unhandledArgs.empty())
      return false;
  } catch (progOptions::ParseFailure &e) {
    std::cerr << "ERROR: Error while parsing option \"" << e.arg << "\" with argument \"" << e.val << "\".\n";
    return false;
  }
  if (err.is_errored) {
    return false;
  }

  //===== print help =====
  if (_argc == 1 || doHelp) {
    std::cout << std::endl << "usage (enc+dec):" << std::endl << "----------------" << std::endl << "  " << _argv[0] << "  [options]" << std::endl << std::endl;
    progOptions::doHelp(std::cout, opts, 120);
    exit(0);
  }

  //===== check parameters =====
  if (CfgParsRun::check()) {
    return false;
  }
  return true;
}


CfgOptionsTest::CfgOptionsTest() : CfgParsTest() {}

bool CfgOptionsTest::init(int _argc, const char **_argv) {
  //----- define program options -----
  bool doHelp = false;
  progOptions::Options opts;
  opts.addOptions()("help", doHelp, false, STR("print this help text"))("ConfigFile,c", progOptions::parseConfigFile, STR("load configuration with specified name"))(
      "Frames,f", orgFrames, orgFrames,
      STR("frames to be encoded as first:num:step or num[:step], with:"
          "\n  first : number of frames to skip at start"
          "\n  num   : number of frames to encode (0:all)"
          "\n  step  : step from on frame to next"
          "\n[default=\""
          << orgFrames << "\"]"))("OrgSize,s", orgImageSize, orgImageSize,
                                  STR("luma size WxH in samples, only for raw data files"
                                      "\n[default="
                                      << orgImageSize << "]"))("OrgFile,o", orgImageSpec, orgImageSpec,
                                                               STR("original data file in form [type[@bd]:]path, with:"
                                                                   "\n  type : pgm (default), yuv400, yuv[420], yuv422, or yuv444"
                                                                   "\n  bd   : bit depth (for yuv types, default = 8)"
                                                                   "\n  path : path to data file"
                                                                   "\n[default=\""
                                                                   << orgImageSpec << "\"]"))("NumberRuns,-numRuns", numRuns, numRuns,
                                                                                              STR("#number of Encoding Runs "
                                                                                                  "\n[default="
                                                                                                  << numRuns << "]"))("MinQP,-minQP", minQP, minQP,
                                                                                                                      STR("minimum quantization parameter"
                                                                                                                          "\n[default="
                                                                                                                          << minQP << "]"))("MaxQP,-maxQP", maxQP, maxQP,
                                                                                                                                            STR("maximum quantization parameter"
                                                                                                                                                "\n[default="
                                                                                                                                                << maxQP << "]"))(
      "DeltaQP,-deltaQP", deltaQP, deltaQP,
      STR("increment for quantization parameter"
          "\n[default="
          << deltaQP << "]"))("Mode,-numModes", numModes, numModes,
                              STR("#number of modes tested in RDO Mode Selection"
                                  "\n[default="
                                  << numModes << "]"))("Verbose,-verbose", verbose, false, STR("print detailed information during testing"))("Pruning,-prune", pruning, 0,
                                                                                                                                             STR("pruning Method for intra prediction mode selection:"
                                                                                                                                                 "\n  0 : default pruning "
                                                                                                                                                 "\n  1 : lagrangian-cost (without hadamard)"
                                                                                                                                                 "\n  2 : lagrangian-cost (with hadamard)"
                                                                                                                                                 "\n  3 : gradient-based (SOBEL)"
                                                                                                                                                 "\n  4 : gradient-based (PREWITT)"
                                                                                                                                                 "\n  5 : most popular modes"));
  addEncBaseOptions(*this, opts);

  //===== parse command line / configuration file options =====
  progOptions::setDefaults(opts);
  progOptions::ErrorReporter err(std::cerr);
  try {
    std::list<const char *> unhandledArgs = progOptions::scanArgv(opts, _argc, _argv, err);
    for (std::list<const char *>::iterator it = unhandledArgs.begin(); it != unhandledArgs.end(); it++) {
      std::cerr << "ERROR: Unhandled argument: '" << *it << "\n";
    }
    if (!unhandledArgs.empty())
      return false;
  } catch (progOptions::ParseFailure &e) {
    std::cerr << "ERROR: Error while parsing option \"" << e.arg << "\" with argument \"" << e.val << "\".\n";
    return false;
  }
  if (err.is_errored) {
    return false;
  }

  //===== print help =====
  if (_argc == 1 || doHelp) {
    std::cout << std::endl << "usage (testing):" << std::endl << "----------------" << std::endl << "  " << _argv[0] << "  [options]" << std::endl << std::endl;
    progOptions::doHelp(std::cout, opts, 120);
    exit(0);
  }

  //===== check parameters =====
  if (CfgParsTest::check()) {
    return false;
  }
  return true;
}

CfgOptionsTrain::CfgOptionsTrain() : CfgParsTest() {}

bool CfgOptionsTrain::init(int _argc, const char **_argv) {
  // identisch zu CfgOptionsTest::init(...)
  bool doHelp = false;
  progOptions::Options opts;
  opts.addOptions()("help", doHelp, false, STR("print this help text"))("ConfigFile,c", progOptions::parseConfigFile, STR("load configuration with specified name"))(
      "Frames,f", orgFrames, orgFrames,
      STR("frames to be encoded as first:num:step or num[:step], with:"
          "\n  first : number of frames to skip at start"
          "\n  num   : number of frames to encode (0:all)"
          "\n  step  : step from on frame to next"
          "\n[default=\""
          << orgFrames << "\"]"))("OrgSize,s", orgImageSize, orgImageSize,
                                  STR("luma size WxH in samples, only for raw data files"
                                      "\n[default="
                                      << orgImageSize << "]"))("OrgFile,o", orgImageSpec, orgImageSpec,
                                                               STR("original data file in form [type[@bd]:]path, with:"
                                                                   "\n  type : pgm (default), yuv400, yuv[420], yuv422, or yuv444"
                                                                   "\n  bd   : bit depth (for yuv types, default = 8)"
                                                                   "\n  path : path to data file"
                                                                   "\n[default=\""
                                                                   << orgImageSpec << "\"]"))("MinQP,-minQP", minQP, minQP,
                                                                                              STR("minimum quantization parameter"
                                                                                                  "\n[default="
                                                                                                  << minQP << "]"))("MaxQP,-maxQP", maxQP, maxQP,
                                                                                                                    STR("maximum quantization parameter"
                                                                                                                        "\n[default="
                                                                                                                        << maxQP << "]"))("DeltaQP,-deltaQP", deltaQP, deltaQP,
                                                                                                                                          STR("increment for quantization parameter"
                                                                                                                                              "\n[default="
                                                                                                                                              << deltaQP << "]"))(
      "Path,-path", path, path, STR(" path to output data file for Training"))("Mode,-numModes", numModes, numModes,
                                                                               STR("#number of modes tested in RDO Mode Selection"
                                                                                   "\n[default="
                                                                                   << numModes << "]"))("Verbose,-verbose", verbose, false, STR("print detailed information during testing"))(
      "Train,-train", training, true, STR("Enables trainmode for Programm"))("Pruning,-prune", pruning, 0,
                                                                             STR("pruning Method for intra prediction mode selection:"
                                                                                 "\n  0 : default pruning "
                                                                                 "\n  1 : lagrangian-cost (without hadamard)"
                                                                                 "\n  2 : lagrangian-cost (with hadamard)"
                                                                                 "\n  3 : gradient-based (SOBEL)"
                                                                                 "\n  4 : gradient-based (PREWITT)"
                                                                                 "\n  5 : most popular modes"));
  addEncBaseOptions(*this, opts);

  progOptions::setDefaults(opts);
  progOptions::ErrorReporter err(std::cerr);
  try {
    std::list<const char *> unhandledArgs = progOptions::scanArgv(opts, _argc, _argv, err);
    for (std::list<const char *>::iterator it = unhandledArgs.begin(); it != unhandledArgs.end(); it++) {
      std::cerr << "ERROR: Unhandled argument: '" << *it << "\n";
    }
    if (!unhandledArgs.empty())
      return false;
  } catch (progOptions::ParseFailure &e) {
    std::cerr << "ERROR: Error while parsing option \"" << e.arg << "\" with argument \"" << e.val << "\".\n";
    return false;
  }
  if (err.is_errored) {
    return false;
  }

  if (_argc == 1 || doHelp) {
    std::cout << std::endl << "usage (training):" << std::endl << "-----------------" << std::endl << "  " << _argv[0] << "  [options]" << std::endl << std::endl;
    progOptions::doHelp(std::cout, opts, 120);
    exit(0);
  }

  if (CfgParsTest::check()) {
    return false;
  }
  return true;
}


CfgOptions::CfgOptions() : m_mode(Mode::INVALID), m_encOptions(), m_decOptions(), m_snrOptions(), m_runOptions(), m_testOptions(), m_trainOptions() {}

bool CfgOptions::init(int _argc, const char **_argv) {
  if (_argc == 1 || std::string(_argv[1]) == std::string("--help")) {
    std::cout << std::endl
              << "encoding:" << std::endl
              << "---------" << std::endl
              << "  " << _argv[0] << "  encode  [options]" << std::endl
              << std::endl
              << "decoding:" << std::endl
              << "---------" << std::endl
              << "  " << _argv[0] << "  decode  [options]" << std::endl
              << std::endl
              << "psnr/rate:" << std::endl
              << "----------" << std::endl
              << "  " << _argv[0] << "  psnr    [options]" << std::endl
              << std::endl
              << "enc/dec/snr:" << std::endl
              << "------------" << std::endl
              << "  " << _argv[0] << "  run     [options]" << std::endl
              << std::endl
              << "testing:" << std::endl
              << "--------" << std::endl
              << "  " << _argv[0] << "  test    [options]" << std::endl
              << std::endl
              << "training:" << std::endl
              << "---------" << std::endl
              << "  " << _argv[0] << "  train   [options]" << std::endl
              << std::endl;
    exit(0);
  }
  if (std::string(_argv[1]) == std::string("encode")) {
    std::ostringstream _oss;
    _oss << _argv[0] << "  encode";
    std::string _str = _oss.str();
    _argv[1] = _str.c_str();
    if (m_encOptions.init(_argc - 1, _argv + 1))
      m_mode = Mode::ENCODE;
  } else if (std::string(_argv[1]) == std::string("decode")) {
    std::ostringstream _oss;
    _oss << _argv[0] << "  decode";
    std::string _str = _oss.str();
    _argv[1] = _str.c_str();
    if (m_decOptions.init(_argc - 1, _argv + 1))
      m_mode = Mode::DECODE;
  } else if (std::string(_argv[1]) == std::string("psnr")) {
    std::ostringstream _oss;
    _oss << _argv[0] << "  psnr";
    std::string _str = _oss.str();
    _argv[1] = _str.c_str();
    if (m_snrOptions.init(_argc - 1, _argv + 1))
      m_mode = Mode::PSNR;
  } else if (std::string(_argv[1]) == std::string("run")) {
    std::ostringstream _oss;
    _oss << _argv[0] << "  run";
    std::string _str = _oss.str();
    _argv[1] = _str.c_str();
    if (m_runOptions.init(_argc - 1, _argv + 1))
      m_mode = Mode::RUN;
  } else if (std::string(_argv[1]) == std::string("test")) {
    std::ostringstream _oss;
    _oss << _argv[0] << "  test";
    std::string _str = _oss.str();
    _argv[1] = _str.c_str();
    if (m_testOptions.init(_argc - 1, _argv + 1))
      m_mode = Mode::TEST;
  } else if (std::string(_argv[1]) == std::string("train")) {
    std::ostringstream _oss;
    _oss << _argv[0] << "  train";
    std::string _str = _oss.str();
    _argv[1] = _str.c_str();
    if (m_trainOptions.init(_argc - 1, _argv + 1))
      m_mode = Mode::TRAIN;
  } else {
    std::cerr << "ERROR: Invalid operation mode \"" << _argv[1] << "\".\n";
  }
  return (m_mode != Mode::INVALID);
}
