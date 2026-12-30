
#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>

#include "mainFuncs.h"
#include "transform.h"


ImageSpec::ImageSpec(const int _bd) : type(ImgType::PGM), bd(_bd), path() {}

FrameSpec::FrameSpec() : first(0), num(0), step(1) {}


std::ostream &operator<<(std::ostream &_os, const ImgType &_t) {
  switch (_t) {
    case ImgType::YUV444:
      _os << "yuv444";
      break;
    case ImgType::YUV422:
      _os << "yuv422";
      break;
    case ImgType::YUV420:
      _os << "yuv420";
      break;
    case ImgType::YUV400:
      _os << "yuv400";
      break;
    case ImgType::PGM:
      _os << "pgm";
      break;
    default:
      ERROR("Unsupported image type.");
      break;
  }
  return _os;
}

std::istream &operator>>(std::istream &_is, ImgType &_t) {
  std::string str;
  _is >> str;
  if (str == std::string("yuv444"))
    _t = ImgType::YUV444;
  else if (str == std::string("yuv422"))
    _t = ImgType::YUV422;
  else if (str == std::string("yuv420"))
    _t = ImgType::YUV420;
  else if (str == std::string("yuv400"))
    _t = ImgType::YUV400;
  else if (str == std::string("yuv")) // use 420 as default
    _t = ImgType::YUV420;
  else if (str == std::string("pgm"))
    _t = ImgType::PGM;
  else
    _is.setstate(std::ios::failbit);
  return _is;
}

std::ostream &operator<<(std::ostream &_os, const ImageSpec &_img) {
  if (_img.type == ImgType::PGM && _img.bd == 0)
    _os << _img.type << ':' << _img.path;
  else
    _os << _img.type << '@' << _img.bd << ':' << _img.path;
  return _os;
}

std::istream &operator>>(std::istream &_is, ImageSpec &_img) {
  std::string str;
  _is >> str;
  size_t cpos = str.find_first_of(':');
  if (cpos == std::string::npos) {
    // no type specified -> infer type as pgm (and don't modify bit depth)
    if (str.empty()) {
      _is.setstate(std::ios::failbit);
    } else {
      _img.type = ImgType::PGM;
      _img.path = str;
    }
    return _is;
  }
  std::string pstr = str.substr(0, cpos);
  std::string path = str.substr(cpos + 1);
  if (pstr.empty() || path.empty()) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  size_t apos = pstr.find_first_of('@');
  if (apos == std::string::npos) {
    // no bd specified -> infer as 8 (or don't modify for PGM)
    ImgType type;
    std::istringstream tis(pstr);
    tis >> type;
    if (tis.fail() || tis.good()) {
      _is.setstate(std::ios::failbit);
      return _is;
    }
    _img.type = type;
    _img.path = path;
    if (_img.type != ImgType::PGM)
      _img.bd = 8;
    return _is;
  }
  std::string tstr = pstr.substr(0, apos);
  std::string bstr = pstr.substr(apos + 1);
  if (tstr.empty() || bstr.empty()) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  ImgType type;
  int bd = 0;
  std::istringstream tis(tstr);
  std::istringstream bis(bstr);
  tis >> type;
  bis >> bd;
  if (tis.fail() || tis.good() || bis.fail() || bis.good()) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  if (bd < 1 || bd > 16) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  _img.type = type;
  _img.bd = bd;
  _img.path = path;
  return _is;
}

std::ostream &operator<<(std::ostream &_os, const FrameSpec &_frm) {
  _os << _frm.first << ':' << _frm.num << ':' << _frm.step;
  return _os;
}

std::istream &operator>>(std::istream &_is, FrameSpec &_frm) {
  int first = 0, num = 0, step = 1;
  std::string fstr, nstr, sstr;
  std::string str;
  _is >> str;
  size_t apos = str.find_first_of(':');
  size_t bpos = str.find_last_of(':');
  if (apos == std::string::npos) {
    // single parameter: num
    nstr = str;
  } else if (apos == bpos) {
    // two parameters: num, step
    nstr = str.substr(0, apos);
    sstr = str.substr(apos + 1);
  } else {
    // three parameters: first, num, step
    fstr = str.substr(0, apos);
    nstr = str.substr(apos + 1, bpos - (apos + 1));
    sstr = str.substr(bpos + 1);
  }
  if (!fstr.empty()) {
    std::istringstream fis(fstr);
    fis >> first;
    if (fis.fail() || fis.good() || first < 0) {
      _is.setstate(std::ios::failbit);
      return _is;
    }
  }
  if (!nstr.empty()) {
    std::istringstream nis(nstr);
    nis >> num;
    if (nis.fail() || nis.good() || num < 0) {
      _is.setstate(std::ios::failbit);
      return _is;
    }
  }
  if (!sstr.empty()) {
    std::istringstream sis(sstr);
    sis >> step;
    if (sis.fail() || sis.good() || step < 1) {
      _is.setstate(std::ios::failbit);
      return _is;
    }
  }
  _frm.first = first;
  _frm.num = num;
  _frm.step = step;
  return _is;
}


CfgParsEncBase::CfgParsEncBase() : EncPars() {}

bool CfgParsEncBase::check() const {
  bool failed = false;
  return failed;
}


CfgParsEnc::CfgParsEnc() : CfgParsEncBase(), orgFrames(), orgImageSize(), orgImageSpec(), recImageSpec(8), bitstreamPath() {}

bool CfgParsEnc::check() const {
  bool failed = CfgParsEncBase::check();
  if (orgImageSpec.path.empty()) {
    std::cerr << "ERROR: No original image file specified." << std::endl;
    failed = true;
  } else if (orgImageSpec.type != ImgType::PGM) {
    if (!orgImageSize.numSamples()) {
      std::cerr << "ERROR: No original image size for YUV file specified." << std::endl;
      failed = true;
    }
  } else {
    if (orgImageSize.numSamples()) {
      std::cerr << "ERROR: Original image size for PGM file specified." << std::endl;
      failed = true;
    }
  }
  if (bitstreamPath.empty()) {
    std::cerr << "ERROR: No bitstream file specified." << std::endl;
    failed = true;
  }
  return failed;
}

ImgFormat CfgParsEnc::orgFormat() const {
  if (orgImageSpec.type == ImgType::PGM)
    return ImgFormat(orgImageSpec.type, 0);
  return ImgFormat(orgImageSpec.type, orgImageSpec.bd, orgImageSize);
}

ImgFormat CfgParsEnc::recFormat() const { return ImgFormat(recImageSpec.type, recImageSpec.bd); }


CfgParsDec::CfgParsDec() : bitstreamPath(), decImageSpec(8) {}

bool CfgParsDec::check() const {
  bool failed = false;
  if (bitstreamPath.empty()) {
    std::cerr << "ERROR: No bitstream file specified." << std::endl;
    failed = true;
  }
  if (decImageSpec.path.empty()) {
    std::cerr << "ERROR: No output image file specified." << std::endl;
    failed = true;
  }
  return failed;
}

ImgFormat CfgParsDec::decFormat() const { return ImgFormat(decImageSpec.type, decImageSpec.bd); }


CfgParsSNR::CfgParsSNR() : orgFrames(), imageSize(), orgImageSpec(), decImageSpec(), bitstreamPath() {}

bool CfgParsSNR::check() const {
  bool failed = false;
  if (orgImageSpec.path.empty()) {
    std::cerr << "ERROR: No original image file specified." << std::endl;
    failed = true;
  }
  if (decImageSpec.path.empty()) {
    std::cerr << "ERROR: No decoded image file specified." << std::endl;
    failed = true;
  }
  if (orgImageSpec.type != ImgType::PGM || decImageSpec.type != ImgType::PGM) {
    if (!imageSize.numSamples()) {
      std::cerr << "ERROR: No image size for YUV file(s) specified." << std::endl;
      failed = true;
    }
  } else if (orgImageSpec.type == ImgType::PGM && decImageSpec.type == ImgType::PGM) {
    if (imageSize.numSamples()) {
      std::cerr << "ERROR: Image size for two PGM files specified." << std::endl;
      failed = true;
    }
  }
  if (!bitstreamPath.empty() && orgFrames.num) {
    std::cerr << "ERROR: Number of original frames should be unrestricted if bitstream is specified." << std::endl;
    failed = true;
  }
  return failed;
}

ImgFormat CfgParsSNR::orgFormat() const {
  if (orgImageSpec.type == ImgType::PGM)
    return ImgFormat(orgImageSpec.type, 0);
  return ImgFormat(orgImageSpec.type, orgImageSpec.bd, imageSize);
}

ImgFormat CfgParsSNR::decFormat() const {
  if (decImageSpec.type == ImgType::PGM)
    return ImgFormat(decImageSpec.type, 0);
  return ImgFormat(decImageSpec.type, decImageSpec.bd, imageSize);
}


CfgParsRun::CfgParsRun() : CfgParsEncBase(), orgFrames(), orgImageSize(), orgImageSpec(), numRuns(1) {}

bool CfgParsRun::check() const {
  bool failed = CfgParsEncBase::check();
  if (orgImageSpec.path.empty()) {
    std::cerr << "ERROR: No original image file specified." << std::endl;
    failed = true;
  } else if (orgImageSpec.type != ImgType::PGM) {
    if (!orgImageSize.numSamples()) {
      std::cerr << "ERROR: No original image size for YUV file specified." << std::endl;
      failed = true;
    }
  } else {
    if (orgImageSize.numSamples()) {
      std::cerr << "ERROR: Original image size for PGM file specified." << std::endl;
      failed = true;
    }
  }
  return failed;
}

ImgFormat CfgParsRun::orgFormat() const {
  if (orgImageSpec.type == ImgType::PGM)
    return ImgFormat(orgImageSpec.type, 0);
  return ImgFormat(orgImageSpec.type, orgImageSpec.bd, orgImageSize);
}


CfgParsTest::CfgParsTest() : CfgParsRun(), minQP(22), maxQP(40), deltaQP(1) {}

bool CfgParsTest::check() const {
  bool failed = CfgParsRun::check();
  if (deltaQP <= 0) {
    std::cerr << "ERROR: Delta QP must be greater than 0." << std::endl;
    failed = true;
  }
  if (maxQP < minQP) {
    std::cerr << "ERROR: Empty QP range specified." << std::endl;
    failed = true;
  }
  return failed;
}


bool encode(const CfgParsEnc &_pars) {
  auto start = std::chrono::high_resolution_clock::now();
  bool failed = false;
  try {
    initTransROM();
    Image orgImg(_pars.orgFormat());
    Encoder encoder(_pars);
    std::ifstream inFile;
    std::ofstream outFile;
    std::ofstream recFile;
    std::ofstream ordFile;
    std::ofstream rrdFile;
    std::ofstream opdFile;
    //----- open files -----
    {
      inFile.open(_pars.orgImageSpec.path, std::ifstream::binary);
      if (!inFile || !inFile.good()) {
        ERROR("Cannot open input image file \"" << _pars.orgImageSpec.path << "\".");
      }
      outFile.open(_pars.bitstreamPath, std::ofstream::binary);
      if (!outFile || !outFile.good()) {
        ERROR("Cannot open output bitstream file \"" << _pars.bitstreamPath << "\".");
      }
      if (!_pars.recImageSpec.path.empty()) {
        recFile.open(_pars.recImageSpec.path, std::ofstream::binary);
        if (!recFile || !recFile.good()) {
          ERROR("Cannot open output image file \"" << _pars.recImageSpec.path << "\".");
        }
      }
    }
    //----- main coding loop -----
    int numCoded = 0;
    for (; numCoded < _pars.orgFrames.num || !_pars.orgFrames.num; numCoded++) {
      int numToRead = (numCoded ? _pars.orgFrames.step : _pars.orgFrames.first + 1);
      if (!orgImg.read(inFile, numToRead)) {
        break;
      }
      encoder.encodePic(orgImg, outFile);
      if (!_pars.recImageSpec.path.empty()) {
        encoder.getRecPic(_pars.recFormat()).write(recFile);
      }
      std::cout << "\r" << (numCoded + 1);
    }
    std::cout << " : ";
    if (!numCoded) {
      ERROR("The first specified picture (#" << _pars.orgFrames.first << ") is not available in data file.");
    }
  } catch (const Exception &_e) {
    std::cerr << _e << std::endl;
    failed = true;
  } catch (...) {
    std::cerr << "ERROR: Unkown error." << std::endl;
    failed = true;
  }
  std::chrono::duration<double> secs = std::chrono::high_resolution_clock::now() - start;
  std::cout << "encoding time = " << std::fixed << std::setprecision(3) << secs.count() << " s\n";
  return failed;
}


bool decode(const CfgParsDec &_pars) {
  auto start = std::chrono::high_resolution_clock::now();
  bool failed = false;
  try {
    initTransROM();
    Decoder decoder;
    std::ifstream inFile(_pars.bitstreamPath, std::ofstream::binary);
    std::ofstream outFile(_pars.decImageSpec.path, std::ofstream::binary);
    if (!inFile || !inFile.good()) {
      ERROR("Cannot open input bitstream file \"" << _pars.bitstreamPath << "\".");
    }
    if (!outFile || !outFile.good()) {
      ERROR("Cannot open output image file \"" << _pars.decImageSpec.path << "\".");
    }
    int numDecoded = 0;
    for (inFile.peek(); inFile.good(); numDecoded++, inFile.peek()) {
      decoder.decodePicture(inFile);
      decoder.getRecPic(_pars.decFormat()).write(outFile);
      std::cout << "\r" << (numDecoded + 1);
    }
    std::cout << " : ";
    if (!numDecoded) {
      ERROR("Could not decode any picture.");
    }
  } catch (const Exception &_e) {
    std::cerr << _e << std::endl;
    failed = true;
  } catch (...) {
    std::cerr << "ERROR: Unkown error." << std::endl;
    failed = true;
  }
  std::chrono::duration<double> secs = std::chrono::high_resolution_clock::now() - start;
  std::cout << "decoding time = " << std::fixed << std::setprecision(3) << secs.count() << " s\n";
  return failed;
}


bool psnr(const CfgParsSNR &_pars) {
  bool failed = false;
  try {
    Image orgImg(_pars.orgFormat());
    Image decImg(_pars.decFormat());
    std::ifstream orgFile(_pars.orgImageSpec.path, std::ifstream::binary);
    std::ifstream decFile(_pars.decImageSpec.path, std::ifstream::binary);
    size_t numBytes = 0;
    if (!orgFile || !orgFile.good()) {
      ERROR("Cannot open original data file \"" << _pars.orgImageSpec.path << "\".");
    }
    if (!decFile || !decFile.good()) {
      ERROR("Cannot open decoded data file \"" << _pars.orgImageSpec.path << "\".");
    }
    if (!_pars.bitstreamPath.empty()) {
      std::ifstream binFile(_pars.bitstreamPath, std::ifstream::binary);
      if (!binFile || !binFile.good()) {
        ERROR("Cannot open bitstream file \"" << _pars.bitstreamPath << "\".");
      }
      binFile.seekg(0, std::ifstream::end);
      numBytes = binFile.tellg();
      if (!binFile || !binFile.good()) {
        ERROR("Cannot get size size of bitstream file \"" << _pars.bitstreamPath << "\".");
      }
      if (!numBytes) {
        ERROR("Bitstream file \"" << _pars.bitstreamPath << "\" is empty.");
      }
    }
    double sumPSNR = 0.0;
    int numFrames = 0;
    size_t numSamples = 0;
    for (; numFrames < _pars.orgFrames.num || !_pars.orgFrames.num; numFrames++) {
      int numToReadOrg = (numFrames ? _pars.orgFrames.step : _pars.orgFrames.first + 1);
      if (!orgImg.read(orgFile, numToReadOrg)) {
        break;
      }
      if (!decImg.read(decFile)) {
        break;
      }
      numSamples += orgImg.size().numSamples();
      sumPSNR += orgImg.psnr(decImg);
    }
    if (!numFrames) {
      ERROR("No frame could be loaded from original or decoded data file.");
    }
    if (!_pars.bitstreamPath.empty()) {
      double avgBPP = 8.0 * double(numBytes) / double(numSamples);
      std::cout << std::fixed << std::setprecision(4) << avgBPP << '\t';
    }
    double avgPSNR = sumPSNR / double(numFrames);
    std::cout << std::fixed << std::setprecision(4) << avgPSNR << std::endl;
  } catch (const Exception &_e) {
    std::cerr << _e << std::endl;
    failed = true;
  } catch (...) {
    std::cerr << "ERROR: Unkown error." << std::endl;
    failed = true;
  }
  return failed;
}


bool writeInfos(int line_index, int numBlocks, double encTime, double decTime, double sumPSNR, std::string path) {
  if (line_index < 0) {
    return false;
  }

  std::ifstream file_in("dat/tmp_data.csv");
  if (!file_in) {
    return false;
  }

  std::ofstream file_out("dat/data.csv", std::ios::app);
  if (!file_out) {
    return false;
  }
  // write Header if line_index = 0
  if (line_index == 0) {
    file_out << "filename,pos_x,pos_y,predId,transId,sumPSNR,encTime,decTime\n";
  }
  std::string line;
  int current_index = 0;

  while (std::getline(file_in, line)) {
    // print current_index and line_index
    // std::cout << "current_index: " << current_index << ", line_index: " << line_index << std::endl;
    if (current_index >= 0 && current_index < 0 + numBlocks) {
      // Erwartetes Format in tmp_data.csv:
      // pos_x,pos_y,predId,transId
      file_out << path << ',' << line << ',' << sumPSNR << ',' << encTime << ',' << decTime << '\n';
    }
    ++current_index;
  }
  // close in/out files
  file_out.close();
  file_in.close();
  // delete tmp_data.csv
  int status = remove("dat/tmp_data.csv");
  if (status != 0) {
    return false;
  }

  return true;
}


int xTest(const CfgParsRun &_pars, int lineindex) {
  Image orgImg(_pars.orgFormat());
  Encoder encoder(_pars);
  Decoder decoder;
  std::ifstream inFile(_pars.orgImageSpec.path, std::ifstream::binary);
  if (!inFile || !inFile.good()) {
    ERROR("Cannot open input image file \"" << _pars.orgImageSpec.path << "\".");
  }

  //===== main loop =====
  int numFrames = 0;
  size_t numBytes = 0;
  size_t numSamples = 0;
  double compare = std::numeric_limits<double>::infinity();
  double sumPSNR = 0.0;
  std::vector<double> encTimes(_pars.numRuns, 0.0);
  double meanEncTime = 0.0;
  double decTime = 0.0;
  for (; numFrames < _pars.orgFrames.num || !_pars.orgFrames.num; numFrames++) {
    int numToRead = (numFrames ? _pars.orgFrames.step : _pars.orgFrames.first + 1);
    if (!orgImg.read(inFile, numToRead)) {
      break;
    }
    std::ostringstream out(std::ostringstream::binary);
    //----- encoding 1x -----
    const auto startEnc = std::chrono::high_resolution_clock::now();
    encoder.encodePic(orgImg, out);
    const std::chrono::duration<double> secsEnc = std::chrono::high_resolution_clock::now() - startEnc;
    encTimes[0] += secsEnc.count();
    meanEncTime += secsEnc.count();
    //----- encoding -----
    std::ostringstream out2(std::ostringstream::binary);
    for (int i = 1; i < _pars.numRuns; i++) {
      const auto startEnc2 = std::chrono::high_resolution_clock::now();
      encoder.encodePic(orgImg, out2);
      const std::chrono::duration<double> secsEnc2 = std::chrono::high_resolution_clock::now() - startEnc2;
      encTimes[i] += secsEnc2.count();
      meanEncTime += secsEnc2.count();
    }
    meanEncTime /= _pars.numRuns;

    //----- bits -----
    const std::string stream = out.str();
    numBytes += stream.length();
    numSamples += orgImg.size().numSamples();

    //----- decoding -----
    std::istringstream in(stream, std::istringstream::binary);
    const auto startDec = std::chrono::high_resolution_clock::now();
    decoder.decodePicture(in);
    const std::chrono::duration<double> secsDec = std::chrono::high_resolution_clock::now() - startDec;
    decTime += secsDec.count();

    //----- psnr -----
    Image decPic = decoder.getRecPic(ImgFormat(_pars.bitDepth));
    compare = std::min(compare, decPic.psnr(encoder.getRecPic(ImgFormat(_pars.bitDepth))));
    sumPSNR += decPic.psnr(orgImg);
    // calculates the num of blocks in the Image
    const int blkW = _pars.blockSize.w;
    const int blkH = _pars.blockSize.h;

    const int numBlkX = (orgImg.size().w + blkW - 1) / blkW; // ceil-div
    const int numBlkY = (orgImg.size().h + blkH - 1) / blkH; // ceil-div
    const int numBlocksThisPic = numBlkX * numBlkY;
    // saves filename, PSNR, encoding time, decoding time at line_index
    if (EncControl(_pars).verbose) {
      writeInfos(lineindex, numBlocksThisPic, encTimes[0], decTime, sumPSNR, _pars.orgImageSpec.path + std::to_string(_pars.qp));
    }
    // update lineindex
    lineindex += numBlocksThisPic;
  }
  if (!numFrames) {
    ERROR("The first specified picture (#" << _pars.orgFrames.first << ") is not available in data file.");
  }
  double bpp = 8.0 * double(numBytes) / double(numSamples);
  double psnr = sumPSNR / double(numFrames);
  //---- output ----
  std::cout << std::fixed << std::setprecision(4) << std::setw(3) << _pars.qp << ":\t" << bpp << " bpp\t" << psnr << " dB\t" << compare << " dB  \t" << std::fixed << std::setprecision(3)
            << meanEncTime << " s  \t" << decTime << " s  \t";
  for (int i = 0; i < _pars.numRuns; i++) {
    std::cout << encTimes[i] << " s  \t";
  }
  std::cout << std::endl;

  return lineindex;
}

void xTrain(const CfgParsRun &_pars) {
  Image orgImg(_pars.orgFormat());
  Encoder encoder(_pars);
  std::ifstream inFile(_pars.orgImageSpec.path, std::ifstream::binary);
  if (!inFile || !inFile.good()) {
    ERROR("Cannot open input image file \"" << _pars.orgImageSpec.path << "\".");
  }
  if (!orgImg.read(inFile, _pars.orgFrames.first + 1)) {
    ERROR(" Could not read image, something is wrong")
  }
  //===== main picutre encoding =====
  std::ostringstream out(std::ostringstream::binary);
  encoder.encodePic(orgImg, out);
  std::cout << "Done with: " << _pars.qp << std::endl;
}


bool run(const CfgParsRun &_pars) {
  bool failed = false;
  try {
    const auto start = std::chrono::high_resolution_clock::now();

    initTransROM();

    //----- run -----
    xTest(_pars, 0);
    const std::chrono::duration<double> secs = std::chrono::high_resolution_clock::now() - start;
    std::cerr << "\nrun time = " << std::fixed << std::setprecision(3) << secs.count() << " s\n";
  } catch (const Exception &_e) {
    std::cerr << _e << std::endl;
    failed = true;
  } catch (...) {
    std::cerr << "ERROR: Unkown error." << std::endl;
    failed = true;
  }
  return failed;
}


bool test(const CfgParsTest &_pars) {
  bool failed = false;
  try {
    const auto start = std::chrono::high_resolution_clock::now();

    initTransROM();

    //----- run -----
    CfgParsRun runPars(_pars);
    int lineindex = 0;
    for (int qp = _pars.minQP; qp <= _pars.maxQP; qp += _pars.deltaQP) {
      runPars.qp = qp;
      lineindex = xTest(runPars, lineindex);
    }
    const std::chrono::duration<double> secs = std::chrono::high_resolution_clock::now() - start;
    std::cerr << "\ntotal time = " << std::fixed << std::setprecision(3) << secs.count() << " s\n";
  } catch (const Exception &_e) {
    std::cerr << _e << std::endl;
    failed = true;
  } catch (...) {
    std::cerr << "ERROR: Unkown error." << std::endl;
    failed = true;
  }
  return failed;
}


bool train(const CfgParsTest &_pars) {
  bool failed = false;
  try {
    const auto start = std::chrono::high_resolution_clock::now();

    initTransROM();

    //----- run -----
    CfgParsRun runPars(_pars);
    for (int qp = _pars.minQP; qp <= _pars.maxQP; qp += _pars.deltaQP) {
      runPars.qp = qp;
      xTrain(runPars);
    }
    const std::chrono::duration<double> secs = std::chrono::high_resolution_clock::now() - start;
    std::cerr << "\ntotal time = " << std::fixed << std::setprecision(3) << secs.count() << " s\n";
  } catch (const Exception &_e) {
    std::cerr << _e << std::endl;
    failed = true;
  } catch (...) {
    std::cerr << "ERROR: Unkown error." << std::endl;
    failed = true;
  }
  return failed;
}
