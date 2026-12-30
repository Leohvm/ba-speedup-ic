
#include "decoder.h"
#include <iomanip>


Decoder::Decoder() :
    m_picHeader(), m_byteStream(), m_entropyDec(m_byteStream, &m_availBlks), m_prediction(), m_transform(), m_quantizer(), m_availBlks(), m_recPic(), m_prdBlk(), m_tmpBlk(), m_trqBlk() {}


size_t Decoder::decodePicture(std::istream &_is) {
  //----- initialize -----
  xInitPicture(_is);

  //----- main decoding -----
  int qtDepth = m_picHeader.qtDepth();
  for (Pos pos; pos.y < m_picHeader.frmSize().h; pos.y += m_picHeader.blkSize().h << qtDepth)
    for (pos.x = 0; pos.x < m_picHeader.frmSize().w; pos.x += m_picHeader.blkSize().w << qtDepth)
      xDecodeQtBlock(pos, qtDepth);

  //----- finish picture -----
  return xFinishPicture();
}


Image Decoder::getRecPic(const ImgFormat &_fmt) const {
  //----- return PGM picture -----
  return m_recPic(m_picHeader.picSize()).toImage(m_picHeader.bitDepth(), _fmt);
}


void Decoder::xInitPicture(std::istream &_is) {
  //---- init byte stream, read picture header, init entropy decoder -----
  m_byteStream.init(_is);
  m_picHeader.read(m_byteStream);
  m_entropyDec.initPicture(m_picHeader);

  //----- re-create picture array -----
  m_recPic.recreate(m_picHeader.frmSize());
  m_prdBlk.recreate(m_picHeader.blkSize(), true);
  m_tmpBlk.recreate(m_picHeader.blkSize(), true);
  m_trqBlk.recreate(m_picHeader.blkSize(), true);

  //----- init prediction -----
  m_prediction.initPicture(m_picHeader, m_availBlks, m_recPic);
  m_transform.initPicture(m_picHeader);
  m_quantizer.initPicture(m_picHeader, m_entropyDec);
  m_availBlks.initPicture(m_picHeader);
}


size_t Decoder::xFinishPicture() {
  //----- uninit -----
  m_quantizer.uninit();
  m_transform.uninit();
  m_prediction.uninit();
  m_entropyDec.finishPicture();
  return m_byteStream.uninit();
}


void Decoder::xDecodeQtBlock(const Pos &_pos, const int _depth) {
  if (_depth) {
    const int d = _depth - 1;
    for (int y = 0; y < 2; y++)
      for (int x = 0; x < 2; x++) {
        const int posx = _pos.x + x * (m_picHeader.blkSize().w << d);
        const int posy = _pos.y + y * (m_picHeader.blkSize().h << d);
        xDecodeQtBlock(Pos(posx, posy), d);
      }
  } else if (_pos < m_picHeader.frmSize()) {
    xDecodeBlock(_pos);
  }
}


void Decoder::xDecodeBlock(const Pos &_pos) {
  Block recBlk = m_recPic(_pos, m_picHeader.blkSize());
  int prId = 0;
  int trId = 0;
  m_entropyDec.readBlock(_pos, m_trqBlk, prId, trId);
  m_quantizer.dequant(m_trqBlk);
  m_tmpBlk = m_transform.invTransform(m_trqBlk, trId);
  m_prediction.initPred(_pos);
  m_tmpBlk += m_prediction.predBlock(prId);
  recBlk = m_tmpBlk.bdClip(m_picHeader.bitDepth());

  m_availBlks.setAvailable(_pos, m_picHeader.blkSize());
  m_availBlks.setIPredMode(_pos, m_picHeader.blkSize(), prId);
}
