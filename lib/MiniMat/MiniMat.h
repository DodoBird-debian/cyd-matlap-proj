#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "Symbolic.h"

namespace mm {
using C = std::complex<float>;
constexpr size_t MAX_ELEMENTS = 2048, MAX_SCRIPT = 16384;
struct Error : std::runtime_error {
  std::string message, file;
  int line = 0, column = 0;
  Error(const std::string& message, const std::string& file = "", int line = 0, int column = 0)
      : std::runtime_error(
            (file.empty() ? "" : file + ":") +
            (line ? std::to_string(line) + ":" + std::to_string(column) + ": " : "") + message),
        message(message),
        file(file),
        line(line),
        column(column) {}
  Error located(const std::string& source, int row, int col) const {
    return Error(message, file.empty() ? source : file, line ? line : row, column ? column : col);
  }
};
struct Closure;
struct Value {
  int rows = 0, cols = 0;
  std::vector<C> d;
  bool text = false, transfer = false, numericResult = false, logical = false;
  sym::S symbolic;
  std::string functionBody;
  std::vector<std::string> parameters;
  std::shared_ptr<const Closure> closure;
  std::vector<float> num, den;
  Value() = default;
  explicit Value(C x) : rows(1), cols(1), d(1, x), numericResult(true) {}
  Value(int r, int c, C x = C{});
  static Value boolean(bool value) {
    Value result(C(value ? 1 : 0));
    result.logical = true;
    return result;
  }
  static Value str(const std::string& s);
  std::string string() const;
  size_t size() const {
    return d.size();
  }
  bool hasResult() const {
    return numericResult || transfer || symbolic || !functionBody.empty();
  }
  bool scalar() const {
    return size() == 1;
  }
  C one() const;
  float real() const;
  bool truth() const;
  C& at(int r, int c) {
    return d.at(r * cols + c);
  }
  C at(int r, int c) const {
    return d.at(r * cols + c);
  }
  C linear(int i) const {
    return at(i % rows, i / rows);
  }
};
struct Curve {
  std::vector<float> x, y;
  bool stem = false;
  std::string style;
};
struct PlotPanel {
  std::vector<Curve> curves;
  std::string title, xlabel, ylabel;
  bool hold = false, grid = false, manual = false;
  float xmin = 0, xmax = 1, ymin = 0, ymax = 1;
  std::vector<std::string> legend;
  int row0 = 0, row1 = 0, col0 = 0, col1 = 0;
};
struct Plot : PlotPanel {
  int panelRows = 1, panelCols = 1, active = 1;
  std::map<int, PlotPanel> panels;
  void clear();
  void subplot(int rows, int cols, const std::vector<int>& indices);
  bool hasData() const;
  size_t points() const;
};
struct Token {
  std::string s;
  int pos = 0, line = 1, column = 1;
  bool string = false;
};
struct Closure {
  int depth = 1;
  std::map<std::string, Value> captures;
  std::vector<Token> tokens;
  std::string file;
};
std::vector<Token> lex(const std::string& s);
std::string format(const Value& v);
class Engine {
 public:
  std::map<std::string, Value> vars;
  Plot plot;
  std::function<void(const std::string&)> output;
  std::function<void()> tick;
  std::function<void()> guard;
  std::function<std::string(const std::string&)> readFile;
  std::function<Value(const std::string&)> input;
  std::vector<Value> outputs;
  size_t steps = 0;
  std::string sourceName;
  void run(const std::string& script, bool reset = false, const std::string& file = "");
  Value eval(const std::string& expression);
  Value call(const std::string& name, const std::vector<Value>& args);
  void checkpoint();

 private:
  int depth = 0, callDepth = 0;
  void checkWorkspace() const;
  struct Stmt {
    std::vector<Token> t;
    bool quiet = false;
  };
  enum Flow { Normal, Break, Continue, Return };
  Flow execute(const std::vector<Stmt>& s, size_t first, size_t last);
  Value evaluate(const std::vector<Token>& t, float endContext = -1);
  std::vector<Stmt> statements(const std::string& script);
  void assign(const std::vector<Token>& lhs, const Value& v);
};
Value binary(const std::string& op, const Value& a, const Value& b);
Value transpose(const Value& a, bool conjugate = true);
}  // namespace mm
