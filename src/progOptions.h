
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <list>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "common.h"


namespace progOptions {
  struct Options;

  struct ParseFailure : public std::exception {
    ParseFailure(std::string arg0, std::string val0) throw() : arg(arg0), val(val0) {}

    ~ParseFailure() throw(){};

    std::string arg;
    std::string val;

    const char *what() const throw() { return "Option Parse Failure"; }
  };

  struct ErrorReporter {
    ErrorReporter(std::ostream &_errOut) : errOut(_errOut), is_errored(0) {}
    virtual ~ErrorReporter() {}
    virtual std::ostream &error(const std::string &where);
    virtual std::ostream &warn(const std::string &where);
    std::ostream &errOut;
    bool is_errored;
  };

  void doHelp(std::ostream &out, Options &opts, unsigned columns = 80);
  std::list<const char *> scanArgv(Options &opts, unsigned argc, const char **argv, ErrorReporter &error_reporter);
  void setDefaults(Options &opts);
  void parseConfigFile(Options &opts, const std::string &filename, ErrorReporter &error_reporter);

  /* OptionBase: Virtual base class for storing information relating to a
   * specific option This base class describes common elements.  Type specific
   * information should be stored in a derived class. */
  struct OptionBase {
    OptionBase(const std::string &name, const std::string &desc) : opt_string(name), opt_desc(desc){};

    virtual ~OptionBase() {}

    /* parse argument arg, to obtain a value for the option */
    virtual void parse(const std::string &, ErrorReporter &) = 0;

    /* set the argument to the default value */
    virtual void setDefault() = 0;

    std::string opt_string;
    std::string opt_desc;
  };

  /** Type specific option storage */
  template<typename T>
  struct Option : public OptionBase {
    Option(const std::string &name, T &storage, T default_val, const std::string &desc) : OptionBase(name, desc), opt_storage(storage), opt_default_val(default_val) {}

    void parse(const std::string &arg, ErrorReporter &);

    void setDefault() { opt_storage = opt_default_val; }

    T &opt_storage;
    T opt_default_val;
  };

  /* Generic parsing */
  template<typename T>
  inline void Option<T>::parse(const std::string &arg, ErrorReporter &) {
    std::istringstream arg_ss(arg, std::istringstream::in);
    arg_ss.exceptions(std::ios::failbit);
    try {
      arg_ss >> opt_storage;
    } catch (...) {
      throw ParseFailure(opt_string, arg);
    }
  }

  /* string parsing is specialized -- copy the whole string, not just the
   * first word */
  template<>
  inline void Option<std::string>::parse(const std::string &arg, ErrorReporter &) {
    opt_storage = arg;
  }

  /* Option class for argument handling using a user provided function */
  struct OptionFunc : public OptionBase {
    typedef void(Func)(Options &, const std::string &, ErrorReporter &);

    OptionFunc(const std::string &name, Options &parent_, Func *func_, const std::string &desc) : OptionBase(name, desc), parent(parent_), func(func_) {}

    void parse(const std::string &arg, ErrorReporter &error_reporter) { func(parent, arg, error_reporter); }

    void setDefault() { return; }

  private:
    Options &parent;
    Func *func;
  };

  template<class T>
  struct OptionFuncObject : public OptionBase {
    typedef void(Func)(T &, const std::string &, const std::string &, ErrorReporter &);

    OptionFuncObject(const std::string &name, T &_obj, Func *func_, const std::string &desc) : OptionBase(name, desc), object(_obj), func(func_) {}

    void parse(const std::string &arg, ErrorReporter &error_reporter) { func(object, OptionBase::opt_string, arg, error_reporter); }

    void setDefault() { return; }

  private:
    T &object;
    Func *func;
  };

  class OptionSpecific;

  struct Options {
    ~Options();

    OptionSpecific addOptions();

    struct Names {
      Names() : opt(0){};
      ~Names() {
        if (opt) {
          delete opt;
        }
      }
      std::list<std::string> opt_long;
      std::list<std::string> opt_short;
      OptionBase *opt;
    };

    void addOption(OptionBase *opt);

    typedef std::list<Names *> NamesPtrList;
    NamesPtrList opt_list;

    typedef std::map<std::string, NamesPtrList> NamesMap;
    NamesMap opt_long_map;
    NamesMap opt_short_map;
  };

  /* Class with templated overloaded operator(), for use by Options::addOptions() */
  class OptionSpecific {
  public:
    OptionSpecific(Options &parent_) : parent(parent_) {}

    /* Add option described by name to the parent Options list,
     * with storage for the option's value
     * with default_val as the default value
     * with desc as an optional help description
     */
    template<typename T>
    OptionSpecific &operator()(const std::string &name, T &storage, T default_val, const std::string &desc = "") {
      parent.addOption(new Option<T>(name, storage, default_val, desc));
      return *this;
    }

    /*
     * Add option described by name to the parent Options list,
     * with desc as an optional help description
     * instead of storing the value somewhere, a function of type
     * OptionFunc::Func is called.  It is upto this function to correctly
     * handle evaluating the option's value.
     */
    OptionSpecific &operator()(const std::string &name, OptionFunc::Func *func, const std::string &desc = "") {
      parent.addOption(new OptionFunc(name, parent, func, desc));
      return *this;
    }

    template<typename T>
    OptionSpecific &operator()(const std::string &name, T &obj, typename OptionFuncObject<T>::Func *func, const std::string &desc = "") {
      parent.addOption(new OptionFuncObject<T>(name, obj, func, desc));
      return *this;
    }

  private:
    Options &parent;
  };

} // namespace progOptions
