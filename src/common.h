#pragma once

#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>


#define ERROR(d)                                                                                                                                                                                       \
  {                                                                                                                                                                                                    \
    std::ostringstream _s_;                                                                                                                                                                            \
    _s_ << d;                                                                                                                                                                                          \
    throw Exception(__FUNCTION__, _s_.str());                                                                                                                                                          \
  }


template<typename T>
std::string operator<<(std::string &&_str, const T &_d) {
  std::ostringstream oss;
  oss << _d;
  return _str.append(oss.str());
}
#define STR(d) (std::string() << d)


class Exception {
public:
  Exception(const std::string &_sFunction, const std::string &_sDescription) : m_sFunction(_sFunction), m_sDescription(_sDescription) {}
  const std::string &getFunction() const { return m_sFunction; }
  const std::string &getDescription() const { return m_sDescription; }

private:
  const std::string m_sFunction;
  const std::string m_sDescription;
};

inline std::ostream &operator<<(std::ostream &_o, const std::string &_s) {
  _o << _s.c_str();
  return _o;
}

inline std::ostream &operator<<(std::ostream &_o, const Exception &_e) {
  _o << "ERROR: " << _e.getFunction() << ": " << _e.getDescription();
  return _o;
}


// redirect stream for given scope
class ScopedRedirect {
public:
  ScopedRedirect(std::ostream &_orgStream, std::ostream &_redirectStream) : m_originalStream(_orgStream), m_originalBuffer(_orgStream.rdbuf(_redirectStream.rdbuf())) {}
  ~ScopedRedirect() { m_originalStream.rdbuf(m_originalBuffer); }

private:
  ScopedRedirect(const ScopedRedirect &);
  ScopedRedirect(ScopedRedirect &&) noexcept;

private:
  std::ostream &m_originalStream;
  std::streambuf *m_originalBuffer;
};


__inline int floor_log2(const int _x) {
  int c = 1;
  while (_x >= (1 << c))
    c++;
  return c - 1;
}


template<typename T>
inline T Clip3(const T minVal, const T maxVal, const T a) {
  return std::min<T>(std::max<T>(minVal, a), maxVal);
} ///< general min/max clip
