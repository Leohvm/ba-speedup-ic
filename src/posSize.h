
#pragma once

#include <iostream>
#include <sstream>
#include <string>

#include "common.h"


class Size {
public:
  Size() : Size(0, 0) {}
  Size(const int _w, const int _h) : w(_w), h(_h) {}
  Size(const Size &_s) : w(_s.w), h(_s.h) {}

  Size &operator=(const Size &_s) {
    w = _s.w;
    h = _s.h;
    return *this;
  }
  int64_t numSamples() const { return int64_t(w) * int64_t(h); }

public:
  int w;
  int h;
};


class Pos {
public:
  Pos() : Pos(0, 0) {}
  Pos(const int _x, const int _y) : x(_x), y(_y) {}
  Pos(const Pos &_p) : x(_p.x), y(_p.y) {}

  Pos &operator=(const Pos &_p) {
    x = _p.x;
    y = _p.y;
    return *this;
  }
  int64_t offset(const size_t _s) const { return int64_t(y) * _s + int64_t(x); }

public:
  int x;
  int y;
};


__inline bool operator<(const Size &_a, const Size &_b) { return (_a.w < _b.w && _a.h < _b.h); }
__inline bool operator<=(const Size &_a, const Size &_b) { return (_a.w <= _b.w && _a.h <= _b.h); }
__inline bool operator==(const Size &_a, const Size &_b) { return (_a.w == _b.w && _a.h == _b.h); }
__inline bool operator>=(const Size &_a, const Size &_b) { return (_a.w >= _b.w && _a.h >= _b.h); }
__inline bool operator>(const Size &_a, const Size &_b) { return (_a.w > _b.w && _a.h > _b.h); }
__inline bool operator!=(const Size &_a, const Size &_b) { return (_a.w != _b.w || _a.h != _b.h); }
__inline bool operator<(const Size &_a, const Pos &_b) { return (_a.w < _b.x && _a.h < _b.y); }
__inline bool operator<=(const Size &_a, const Pos &_b) { return (_a.w <= _b.x && _a.h <= _b.y); }
__inline bool operator==(const Size &_a, const Pos &_b) { return (_a.w == _b.x && _a.h == _b.y); }
__inline bool operator>=(const Size &_a, const Pos &_b) { return (_a.w >= _b.x && _a.h >= _b.y); }
__inline bool operator>(const Size &_a, const Pos &_b) { return (_a.w > _b.x && _a.h > _b.y); }
__inline bool operator!=(const Size &_a, const Pos &_b) { return (_a.w != _b.x || _a.h != _b.y); }
__inline bool operator<(const Pos &_a, const Size &_b) { return (_a.x < _b.w && _a.y < _b.h); }
__inline bool operator<=(const Pos &_a, const Size &_b) { return (_a.x <= _b.w && _a.y <= _b.h); }
__inline bool operator==(const Pos &_a, const Size &_b) { return (_a.x == _b.w && _a.y == _b.h); }
__inline bool operator>=(const Pos &_a, const Size &_b) { return (_a.x >= _b.w && _a.y >= _b.h); }
__inline bool operator>(const Pos &_a, const Size &_b) { return (_a.x > _b.w && _a.y > _b.h); }
__inline bool operator!=(const Pos &_a, const Size &_b) { return (_a.x != _b.w || _a.y != _b.h); }
__inline bool operator<(const Pos &_a, const Pos &_b) { return (_a.x < _b.x && _a.y < _b.y); }
__inline bool operator<=(const Pos &_a, const Pos &_b) { return (_a.x <= _b.x && _a.y <= _b.y); }
__inline bool operator==(const Pos &_a, const Pos &_b) { return (_a.x == _b.x && _a.y == _b.y); }
__inline bool operator>=(const Pos &_a, const Pos &_b) { return (_a.x >= _b.x && _a.y >= _b.y); }
__inline bool operator>(const Pos &_a, const Pos &_b) { return (_a.x > _b.x && _a.y > _b.y); }
__inline bool operator!=(const Pos &_a, const Pos &_b) { return (_a.x != _b.x || _a.y != _b.y); }

__inline Size &operator+=(Size &_a, const Size &_b) {
  _a.w += _b.w;
  _a.h += _b.h;
  return _a;
}
__inline Size &operator+=(Size &_a, const Pos &_b) {
  _a.w += _b.x;
  _a.h += _b.y;
  return _a;
}
__inline Pos &operator+=(Pos &_a, const Size &_b) {
  _a.x += _b.w;
  _a.y += _b.h;
  return _a;
}
__inline Pos &operator+=(Pos &_a, const Pos &_b) {
  _a.x += _b.x;
  _a.y += _b.y;
  return _a;
}
__inline Size &operator-=(Size &_a, const Size &_b) {
  _a.w -= _b.w;
  _a.h -= _b.h;
  return _a;
}
__inline Size &operator-=(Size &_a, const Pos &_b) {
  _a.w -= _b.x;
  _a.h -= _b.y;
  return _a;
}
__inline Pos &operator-=(Pos &_a, const Size &_b) {
  _a.x -= _b.w;
  _a.y -= _b.h;
  return _a;
}
__inline Pos &operator-=(Pos &_a, const Pos &_b) {
  _a.x -= _b.x;
  _a.y -= _b.y;
  return _a;
}

__inline Size operator+(const Size &_a, const Size &_b) { return Size(_a.w + _b.w, _a.h + _b.h); }
__inline Size operator+(const Size &_a, const Pos &_b) { return Size(_a.w + _b.x, _a.h + _b.y); }
__inline Pos operator+(const Pos &_a, const Size &_b) { return Pos(_a.x + _b.w, _a.y + _b.h); }
__inline Pos operator+(const Pos &_a, const Pos &_b) { return Pos(_a.x + _b.x, _a.y + _b.y); }
__inline Size operator-(const Size &_a, const Size &_b) { return Size(_a.w - _b.w, _a.h - _b.h); }
__inline Size operator-(const Size &_a, const Pos &_b) { return Size(_a.w - _b.x, _a.h - _b.y); }
__inline Pos operator-(const Pos &_a, const Size &_b) { return Pos(_a.x - _b.w, _a.y - _b.h); }
__inline Pos operator-(const Pos &_a, const Pos &_b) { return Pos(_a.x - _b.x, _a.y - _b.y); }


__inline std::ostream &operator<<(std::ostream &_os, const Size &_s) {
  _os << _s.w << 'x' << _s.h;
  return _os;
}

__inline std::ostream &operator<<(std::ostream &_os, const Pos &_p) {
  _os << '(' << _p.x << ',' << _p.y << ')';
  return _os;
}


__inline std::istream &operator>>(std::istream &_is, Size &_s) {
  std::string str;
  _is >> str;
  size_t xpos = str.find_first_of('x');
  if (xpos == std::string::npos) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  std::string wstr = str.substr(0, xpos);
  std::string hstr = str.substr(xpos + 1);
  if (wstr.empty() || hstr.empty()) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  int width = 0, height = 0;
  std::istringstream wis(wstr);
  std::istringstream his(hstr);
  wis >> width;
  his >> height;
  if (wis.fail() || wis.good() || his.fail() || his.good()) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  _s = Size(width, height);
  return _is;
}

__inline std::istream &operator>>(std::istream &_is, Pos &_p) {
  std::string str;
  _is >> str;
  size_t bpos = str.find_first_of('(');
  if (bpos == std::string::npos) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  size_t cpos = str.find_first_of(',', bpos);
  if (cpos == std::string::npos) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  size_t epos = str.find_first_of(')', cpos);
  if (epos == std::string::npos) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  std::string xstr = str.substr(bpos + 1, cpos);
  std::string ystr = str.substr(cpos + 1, epos);
  if (xstr.empty() || ystr.empty()) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  int x = 0, y = 0;
  std::istringstream xis(xstr);
  std::istringstream yis(ystr);
  xis >> x;
  yis >> y;
  if (xis.fail() || xis.good() || yis.fail() || yis.good()) {
    _is.setstate(std::ios::failbit);
    return _is;
  }
  _p = Pos(x, y);
  return _is;
}
