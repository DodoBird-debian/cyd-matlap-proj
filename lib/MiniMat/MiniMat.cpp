#include "MiniMat.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <new>
#include <sstream>
namespace mm {
struct SourceScope {
  std::string& current;
  std::string previous;
  SourceScope(std::string& current, const std::string& next) : current(current), previous(current) {
    current = next;
  }
  ~SourceScope() {
    current = std::move(previous);
  }
};
// Install a callee workspace only after any required copy succeeds. Restore
// the caller on every exit, including allocation/guard failures while binding
// parameters (which happen before the function body starts executing).
struct VariableFrame {
  std::map<std::string, Value>& current;
  std::map<std::string, Value> saved;
  int& depth;
  VariableFrame(std::map<std::string, Value>& current, int& depth, bool inherit)
      : current(current), depth(depth) {
    std::map<std::string, Value> local;
    if (inherit)
      local = current;
    saved = std::move(current);
    current = std::move(local);
    ++depth;
  }
  ~VariableFrame() {
    current = std::move(saved);
    --depth;
  }
};
static void need(bool b, const std::string& s) {
  if (!b)
    throw Error(s);
}
Value::Value(int r, int c, C x) : rows(r), cols(c), numericResult(true) {
  need(r >= 0 && c >= 0 && size_t(r) * c <= MAX_ELEMENTS, "Array limit: 2048 elements");
  d.assign(r * c, x);
}
Value Value::str(const std::string& s) {
  Value v(1, s.size());
  v.text = true;
  for (size_t i = 0; i < s.size(); ++i) v.d[i] = C((unsigned char)s[i]);
  return v;
}
static unsigned char character(C z) {
  float x = z.real();
  need(z.imag() == 0 && std::isfinite(x) && x >= 0 && x <= 255 && x == std::floor(x),
       "Character code must be an integer 0..255");
  return static_cast<unsigned char>(x);
}
std::string Value::string() const {
  std::string s;
  for (auto z : d) s += char(character(z));
  return s;
}
C Value::one() const {
  if (symbolic) {
    auto z = sym::evaluate(symbolic);
    return C(z.real(), z.imag());
  }
  need(scalar(), "Expected a scalar");
  return d[0];
}
float Value::real() const {
  C z = one();
  need(std::abs(z.imag()) < 1e-6f, "Expected real value");
  return z.real();
}
bool Value::truth() const {
  if (d.empty())
    return false;
  for (auto z : d)
    if (z == C{})
      return false;
  return true;
}
void Plot::clear() {
  static_cast<PlotPanel&>(*this) = PlotPanel{};
  panels.clear();
  panelRows = panelCols = active = 1;
}
bool Plot::hasData() const {
  if (!curves.empty())
    return true;
  for (const auto& item : panels)
    if (!item.second.curves.empty())
      return true;
  return false;
}
size_t Plot::points() const {
  size_t count = 0;
  for (const auto& curve : curves) count += curve.x.size();
  for (const auto& item : panels)
    for (const auto& curve : item.second.curves) count += curve.x.size();
  return count;
}
void Plot::subplot(int rows, int cols, const std::vector<int>& indices) {
  need(rows >= 1 && cols >= 1 && rows * cols <= 4 && !indices.empty(), "subplot: at most 4 panels");
  int r0 = rows, r1 = 0, c0 = cols, c1 = 0;
  for (int index : indices) {
    need(index >= 1 && index <= rows * cols, "subplot index out of range");
    int r = (index - 1) / cols, c = (index - 1) % cols;
    r0 = std::min(r0, r);
    r1 = std::max(r1, r);
    c0 = std::min(c0, c);
    c1 = std::max(c1, c);
  }
  need(int(indices.size()) == (r1 - r0 + 1) * (c1 - c0 + 1),
       "subplot indices must fill a rectangle");
  if (rows != panelRows || cols != panelCols) {
    clear();
    panelRows = rows;
    panelCols = cols;
    active = 0;
  }
  int key = r0 * cols + c0 + 1;
  if (active == key && row0 == r0 && row1 == r1 && col0 == c0 && col1 == c1)
    return;
  if (active)
    panels[active] = std::move(static_cast<PlotPanel&>(*this));
  static_cast<PlotPanel&>(*this) = PlotPanel{};
  for (auto it = panels.begin(); it != panels.end();) {
    auto& p = it->second;
    bool intersects = !(p.row1 < r0 || p.row0 > r1 || p.col1 < c0 || p.col0 > c1);
    if (intersects) {
      if (p.row0 == r0 && p.row1 == r1 && p.col0 == c0 && p.col1 == c1)
        static_cast<PlotPanel&>(*this) = std::move(p);
      it = panels.erase(it);
    } else
      ++it;
  }
  active = key;
  row0 = r0;
  row1 = r1;
  col0 = c0;
  col1 = c1;
}
static std::string number(C z) {
  char b[96];
  if (std::abs(z.imag()) < 1e-6f)
    snprintf(b, sizeof b, "%.6g", double(z.real()));
  else
    snprintf(b, sizeof b, "%.6g%+.6gi", double(z.real()), double(z.imag()));
  return b;
}
std::string format(const Value& v) {
  if (v.symbolic)
    return sym::print(v.symbolic);
  if (!v.functionBody.empty()) {
    std::string args;
    for (const auto& name : v.parameters) {
      if (!args.empty())
        args += ',';
      args += name;
    }
    return "@(" + args + ") " + v.functionBody;
  }
  if (v.transfer)
    return "Continuous-time SISO transfer function";
  if (v.text) {
    std::string s;
    for (int r = 0; r < v.rows; ++r) {
      if (r)
        s += '\n';
      for (int c = 0; c < v.cols; ++c) s += char(character(v.at(r, c)));
    }
    return s;
  }
  std::string s;
  for (int r = 0; r < v.rows; ++r) {
    for (int c = 0; c < v.cols; ++c) {
      if (c)
        s += "  ";
      s += number(v.at(r, c));
      if (s.size() > 4096)
        return s += " ...";
    }
    if (r + 1 < v.rows)
      s += '\n';
  }
  return v.size() ? s : "[]";
}
std::vector<Token> lex(const std::string& s) {
  std::vector<Token> t;
  int line = 1;
  bool operand = true;
  int bracketDepth = 0, parenDepth = 0;
  std::vector<int> anonymousHeaders;
  for (size_t i = 0; i < s.size();) {
    char c = s[i];
    if (c == '\r' || c == ' ' || c == '\t') {
      ++i;
      continue;
    }
    if (c == '%') {
      while (i < s.size() && s[i] != '\n') ++i;
      continue;
    }
    if (s.compare(i, 3, "...") == 0) {
      while (i < s.size() && s[i] != '\n') ++i;
      if (i < s.size()) {
        ++i;
        ++line;
      }
      continue;
    }
    Token a;
    a.pos = i;
    a.line = line;
    size_t previousNewline = i ? s.rfind('\n', i - 1) : std::string::npos;
    a.column = previousNewline == std::string::npos ? i + 1 : i - previousNewline;
    if (c == '\n') {
      a.s = "\n";
      ++i;
      ++line;
      operand = true;
    } else if (c == '\'' && (operand || (bracketDepth > 0 && i > 0 &&
                                         std::isspace(static_cast<unsigned char>(s[i - 1]))))) {
      a.string = true;
      ++i;
      bool closed = false;
      while (i < s.size()) {
        if (s[i] == '\'') {
          if (i + 1 < s.size() && s[i + 1] == '\'') {
            a.s += '\'';
            i += 2;
            continue;
          }
          ++i;
          closed = true;
          break;
        }
        if (s[i] == '\n')
          throw Error("Unterminated string before newline", "", a.line, a.column);
        a.s += s[i++];
      }
      if (!closed)
        throw Error("Unterminated string", "", a.line, a.column);
      operand = false;
    } else if (std::isdigit(static_cast<unsigned char>(c)) ||
               (c == '.' && i + 1 < s.size() &&
                std::isdigit(static_cast<unsigned char>(s[i + 1])))) {
      char* e;
      std::strtof(s.c_str() + i, &e);
      size_t n = e - (s.c_str() + i);
      if (n && s[i + n - 1] == '.' && i + n < s.size() &&
          std::string("*/^\\'").find(s[i + n]) != std::string::npos)
        --n;
      a.s = s.substr(i, n);
      i += n;
      if (i < s.size() && (s[i] == 'i' || s[i] == 'j'))
        a.s += s[i++];
      operand = false;
    } else if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
      while (i < s.size() && (std::isalnum(static_cast<unsigned char>(s[i])) || s[i] == '_'))
        a.s += s[i++];
      operand = false;
    } else {
      a.s = c;
      bool anonymousBody = false;
      if (c == '(') {
        ++parenDepth;
        if (!t.empty() && !t.back().string && t.back().s == "@")
          anonymousHeaders.push_back(parenDepth);
      } else if (c == ')') {
        if (!anonymousHeaders.empty() && anonymousHeaders.back() == parenDepth) {
          anonymousBody = true;
          anonymousHeaders.pop_back();
        }
        --parenDepth;
      }
      if (c == '[')
        ++bracketDepth;
      if (c == ']')
        --bracketDepth;
      ++i;
      if (i < s.size()) {
        std::string p = a.s + s[i];
        if (p == ".*" || p == "./" || p == ".^" || p == ".'" || p == "<=" || p == ">=" ||
            p == "==" || p == "~=" || p == "&&" || p == "||" || p == ".\\") {
          a.s = p;
          ++i;
        }
      }
      operand = anonymousBody || !(a.s == ")" || a.s == "]" || a.s == "'" || a.s == ".'");
    }
    t.push_back(a);
    need(t.size() <= 8192, "Too many tokens");
  }
  return t;
}
Value transpose(const Value& a, bool conjugate) {
  need(!a.transfer && !a.symbolic && a.functionBody.empty(),
       "Transpose requires numeric or character arrays");
  Value b(a.cols, a.rows);
  b.text = a.text;
  b.logical = a.logical;
  for (int r = 0; r < a.rows; ++r)
    for (int c = 0; c < a.cols; ++c) b.at(c, r) = conjugate ? std::conj(a.at(r, c)) : a.at(r, c);
  return b;
}
static Value solve(Value a, Value b) {
  need(a.rows == a.cols && a.rows == b.rows, "Solve requires square A and matching rows");
  int n = a.rows;
  for (int r = 0; r < n; ++r) {
    float scale = 0;
    for (int c = 0; c < n; ++c) {
      need(std::isfinite(a.at(r, c).real()) && std::isfinite(a.at(r, c).imag()),
           "Solve requires finite coefficients");
      scale = std::max(scale, std::abs(a.at(r, c)));
    }
    need(scale > 0 && std::isfinite(scale), "Singular matrix");
    for (int c = 0; c < n; ++c) a.at(r, c) /= scale;
    for (int c = 0; c < b.cols; ++c) {
      b.at(r, c) /= scale;
      need(std::isfinite(b.at(r, c).real()) && std::isfinite(b.at(r, c).imag()),
           "Solve overflow/nonfinite right-hand side");
    }
  }
  for (int k = 0; k < n; ++k) {
    int p = k;
    for (int r = k + 1; r < n; ++r)
      if (std::abs(a.at(r, k)) > std::abs(a.at(p, k)))
        p = r;
    need(std::abs(a.at(p, k)) > 8 * std::numeric_limits<float>::epsilon(),
         "Singular or ill-conditioned matrix at float precision");
    for (int c = 0; c < n; ++c) std::swap(a.at(k, c), a.at(p, c));
    for (int c = 0; c < b.cols; ++c) std::swap(b.at(k, c), b.at(p, c));
    C q = a.at(k, k);
    for (int c = k; c < n; ++c) a.at(k, c) /= q;
    for (int c = 0; c < b.cols; ++c) b.at(k, c) /= q;
    for (int r = 0; r < n; ++r)
      if (r != k) {
        q = a.at(r, k);
        for (int c = k; c < n; ++c) a.at(r, c) -= q * a.at(k, c);
        for (int c = 0; c < b.cols; ++c) b.at(r, c) -= q * b.at(k, c);
      }
  }
  for (auto z : b.d) need(std::isfinite(z.real()) && std::isfinite(z.imag()), "Solve overflow");
  return b;
}
static sym::S asSymbol(const Value& v) {
  if (v.symbolic)
    return v.symbolic;
  C z = v.one();
  return sym::constant(sym::Z(z.real(), z.imag()));
}
static Value symbolicValue(sym::S s) {
  Value v(C{});
  v.symbolic = s;
  return v;
}
Value binary(const std::string& op, const Value& a, const Value& b) {
  need(!a.transfer && !b.transfer && a.functionBody.empty() && b.functionBody.empty(),
       "Operator requires numeric or symbolic arrays");
  if (a.symbolic || b.symbolic) {
    std::string o = op;
    if (o.size() == 2 && o[0] == '.')
      o = o.substr(1);
    need(o == "+" || o == "-" || o == "*" || o == "/" || o == "^", "Unsupported symbolic operator");
    return symbolicValue(sym::make(o, asSymbol(a), asSymbol(b)));
  }
  if (op == "*" && !a.scalar() && !b.scalar()) {
    need(a.cols == b.rows, "Cannot multiply " + std::to_string(a.rows) + "x" +
                               std::to_string(a.cols) + " by " + std::to_string(b.rows) + "x" +
                               std::to_string(b.cols) + "; inner dimensions must match");
    Value v(a.rows, b.cols);
    for (int r = 0; r < v.rows; ++r)
      for (int c = 0; c < v.cols; ++c)
        for (int k = 0; k < a.cols; ++k) v.at(r, c) += a.at(r, k) * b.at(k, c);
    return v;
  }
  if (op == "\\")
    return a.scalar() ? binary("./", b, a) : solve(a, b);
  if (op == "/" && !b.scalar())
    return transpose(solve(transpose(b, false), transpose(a, false)), false);
  if (op == "^" && !a.scalar()) {
    float f = b.real();
    need(f == std::floor(f) && std::abs(f) <= 64 && a.rows == a.cols,
         "Matrix power needs square matrix, integer exponent <=64");
    int n = int(f);
    Value v(a.rows, a.cols);
    for (int i = 0; i < a.rows; ++i) v.at(i, i) = 1;
    Value base = a;
    if (n < 0) {
      base = solve(a, v);
      n = -n;
    }
    while (n) {
      if (n & 1)
        v = binary("*", v, base);
      n >>= 1;
      if (n)
        base = binary("*", base, base);
    }
    return v;
  }
  need(a.scalar() || b.scalar() || (a.rows == b.rows && a.cols == b.cols),
       "Array dimensions disagree: " + std::to_string(a.rows) + "x" + std::to_string(a.cols) +
           " and " + std::to_string(b.rows) + "x" + std::to_string(b.cols));
  Value v(a.scalar() ? b.rows : a.rows, a.scalar() ? b.cols : a.cols);
  v.logical = op == "==" || op == "~=" || op == "<" || op == ">" || op == "<=" || op == ">=" ||
              op == "&" || op == "|" || op == "&&" || op == "||";
  for (size_t i = 0; i < v.size(); ++i) {
    C x = a.d[a.scalar() ? 0 : i], y = b.d[b.scalar() ? 0 : i], z;
    if (x.imag() == 0)
      x.imag(0);
    if (y.imag() == 0)
      y.imag(0);
    if (op == "+")
      z = x + y;
    else if (op == "-")
      z = x - y;
    else if (op == "*" || op == ".*")
      z = x * y;
    else if (op == "/" || op == "./") {
      need(y != C{}, "Division by zero");
      z = x / y;
    } else if (op == ".\\") {
      need(x != C{}, "Division by zero");
      z = y / x;
    } else if (op == "^" || op == ".^") {
      if (y.imag() == 0 && std::isfinite(y.real()) && y.real() == std::floor(y.real()) &&
          std::abs(y.real()) <= 64) {
        int exponent = int(y.real());
        bool inverse = exponent < 0;
        exponent = std::abs(exponent);
        z = C(1);
        C base = x;
        while (exponent) {
          if (exponent & 1)
            z *= base;
          exponent >>= 1;
          if (exponent)
            base *= base;
        }
        if (inverse) {
          need(z != C{}, "Division by zero in power");
          z = C(1) / z;
        }
      } else if (x.imag() == 0 && y.imag() == 0 && x.real() >= 0)
        z = C(std::pow(x.real(), y.real()));
      else
        z = std::pow(x, y);
    } else if (op == "==")
      z = float(x == y);
    else if (op == "~=")
      z = float(x != y);
    else if (op == "<")
      z = float(x.real() < y.real());
    else if (op == ">")
      z = float(x.real() > y.real());
    else if (op == "<=")
      z = float(x.real() <= y.real());
    else if (op == ">=")
      z = float(x.real() >= y.real());
    else if (op == "&" || op == "&&")
      z = float(x != C{} && y != C{});
    else if (op == "|" || op == "||")
      z = float(x != C{} || y != C{});
    else
      throw Error("Unknown operator " + op);
    v.d[i] = z;
  }
  return v;
}
static bool identifier(const Token& t) {
  return !t.string && !t.s.empty() &&
         (std::isalpha(static_cast<unsigned char>(t.s[0])) || t.s[0] == '_');
}
static Value numericIndex(const Value& index, int limit) {
  if (!index.logical)
    return index;
  int count = 0;
  for (size_t i = 0; i < index.size(); ++i)
    if (index.linear(i) != C{}) {
      need(i < size_t(limit), "Logical index contains true outside array bounds");
      ++count;
    }
  Value result(1, count);
  int next = 0;
  for (size_t i = 0; i < index.size(); ++i)
    if (index.linear(i) != C{})
      result.d[next++] = C(i + 1);
  return result;
}
class Parser {
  Engine& e;
  const std::vector<Token>& t;
  size_t p = 0;
  int nesting = 0;
  bool syntaxOnly = false;
  float endValue = -1;
  bool is(const std::string& s) const {
    return p < t.size() && t[p].s == s && !t[p].string;
  }
  bool take(const std::string& s) {
    if (is(s)) {
      ++p;
      return true;
    }
    return false;
  }
  void expect(const std::string& s) {
    need(take(s), "Expected '" + s + "'");
  }
  static int prec(const std::string& s) {
    if (s == "||")
      return 1;
    if (s == "&&")
      return 2;
    if (s == "|")
      return 3;
    if (s == "&")
      return 4;
    if (s == "==" || s == "~=" || s == "<" || s == ">" || s == "<=" || s == ">=")
      return 5;
    if (s == ":")
      return 6;
    if (s == "+" || s == "-")
      return 7;
    if (s == "*" || s == "/" || s == "\\" || s == ".*" || s == "./" || s == ".\\")
      return 8;
    if (s == "^" || s == ".^")
      return 10;
    return 0;
  }
  Value expr(int level = 1) {
    if (e.guard)
      e.guard();
    need(++nesting <= 12, "Expression nesting limit");
    Value a;
    bool unary = is("+") || is("-") || is("~");
    if (take("+")) {
      a = expr(9);
      need(syntaxOnly || (!a.transfer && a.functionBody.empty()),
           "Unary sign requires numeric or symbolic arrays");
      a.logical = false;
      a.text = false;
    } else if (take("-")) {
      a = expr(9);
      need(syntaxOnly || (!a.transfer && a.functionBody.empty()),
           "Unary sign requires numeric or symbolic arrays");
      a.logical = false;
      a.text = false;
      if (a.symbolic)
        a = symbolicValue(sym::make("*", sym::constant(-1), a.symbolic));
      else
        for (auto& x : a.d) x = -x;
    } else if (take("~")) {
      a = expr(9);
      need(syntaxOnly || (!a.symbolic && !a.transfer && a.functionBody.empty()),
           "Logical operation requires numeric arrays");
      for (auto& x : a.d) x = float(x == C{});
      a.logical = true;
      a.text = false;
    } else
      a = primary();
    if (unary)
      e.outputs.clear();
    for (;;) {
      if (level <= 10 && take("'")) {
        if (!syntaxOnly)
          a = transpose(a);
        e.outputs.clear();
        continue;
      }
      if (level <= 10 && take(".'")) {
        if (!syntaxOnly)
          a = transpose(a, false);
        e.outputs.clear();
        continue;
      }
      if (p >= t.size())
        break;
      std::string op = t[p].s;
      int q = t[p].string ? 0 : prec(op);
      if (q < level || !q)
        break;
      // A whitespace-separated signed value starts the next matrix entry.
      if (matrixMode && (op == "-" || op == "+") && p > 0 && t[p].pos > tokenEnd(p - 1) &&
          p + 1 < t.size() && t[p + 1].pos == t[p].pos + 1)
        break;
      Token operatorToken = t[p++];
      if (!syntaxOnly && (op == "&&" || op == "||")) {
        need(a.scalar(), "Short-circuit logic requires scalars");
        if ((op == "&&" && !a.truth()) || (op == "||" && a.truth())) {
          // Parse skipped operands with the same grammar and precedence, but
          // suppress lookup, dispatch and numeric evaluation. Matrix boundaries
          // and malformed syntax must behave exactly like evaluated operands.
          struct SyntaxScope {
            bool& flag;
            explicit SyntaxScope(bool& flag) : flag(flag) {
              flag = true;
            }
            ~SyntaxScope() {
              flag = false;
            }
          } scope(syntaxOnly);
          expr(q + 1);
          e.outputs.clear();
          a = Value::boolean(op == "||");
          continue;
        }
      }
      Value b = expr(q + 1);
      e.outputs.clear();
      if (syntaxOnly) {
        if (op == ":" && take(":"))
          expr(q + 1);
        a = Value(C(1));
        continue;
      }
      if (op == "&&" || op == "||")
        need(b.scalar(), "Short-circuit logic requires scalars");
      if (op == ":") {
        float start = a.real(), step = 1, last = b.real();
        if (take(":")) {
          step = last;
          last = expr(q + 1).real();
        }
        need(std::isfinite(start) && std::isfinite(step) && std::isfinite(last) && step != 0,
             "Invalid colon range");
        double nf = (double(last) - start) / step;
        need(nf < MAX_ELEMENTS, "Colon range too large");
        int n = nf < 0 ? 0 : int(std::floor(nf + 1e-5f)) + 1;
        a = Value(1, n);
        for (int i = 0; i < n; ++i) a.d[i] = float(double(start) + i * double(step));
      } else {
        try {
          a = binary(op, a, b);
        } catch (const Error& error) {
          throw error.located(e.sourceName, operatorToken.line, operatorToken.column);
        }
      }
      e.checkpoint();
    }
    --nesting;
    return a;
  }
  int tokenEnd(size_t i) const {
    return t[i].pos + t[i].s.size() +
           (t[i].string ? 2 + std::count(t[i].s.begin(), t[i].s.end(), '\'') : 0);
  }
  bool matrixMode = false;
  Value primary() {
    need(p < t.size(), "Expected expression");
    Token tok = t[p++];
    e.outputs.clear();
    Value v;
    if (tok.string)
      return Value::str(tok.s);
    if (tok.s == "@") {
      expect("(");
      if (!take(")")) {
        do {
          need(p < t.size() && identifier(t[p]), "Anonymous function needs parameter name");
          need(std::find(v.parameters.begin(), v.parameters.end(), t[p].s) == v.parameters.end(),
               "Duplicate function parameter");
          v.parameters.push_back(t[p++].s);
        } while (take(","));
        expect(")");
      }
      need(p < t.size(), "Anonymous function needs body");
      auto closure = std::make_shared<Closure>();
      closure->file = e.sourceName;
      closure->tokens.assign(t.begin() + p, t.end());
      for (; p < t.size(); ++p) {
        if (t[p].string) {
          v.functionBody += '\'';
          for (char c : t[p].s) {
            v.functionBody += c;
            if (c == '\'')
              v.functionBody += c;
          }
          v.functionBody += "' ";
        } else
          v.functionBody += t[p].s + " ";
        if (identifier(t[p]) &&
            std::find(v.parameters.begin(), v.parameters.end(), t[p].s) == v.parameters.end()) {
          auto found = syntaxOnly ? e.vars.end() : e.vars.find(t[p].s);
          if (found != e.vars.end() && !closure->captures.count(t[p].s)) {
            if (e.guard)
              e.guard();
            if (found->second.closure) {
              closure->depth = std::max(closure->depth, found->second.closure->depth + 1);
              need(closure->depth <= 8, "Function capture nesting limit");
            }
            closure->captures.emplace(found->first, found->second);
          }
        }
      }
      v.closure = std::move(closure);
      return v;
    }
    if (tok.s == "(") {
      bool old = matrixMode;
      matrixMode = false;
      v = expr();
      expect(")");
      matrixMode = old;
      return v;
    }
    if (tok.s == "[") {
      std::vector<std::vector<Value>> rows(1);
      bool old = matrixMode;
      matrixMode = true;
      while (!take("]")) {
        need(p < t.size(), "Unclosed matrix");
        if (take(";") || take("\n")) {
          if (!rows.back().empty())
            rows.emplace_back();
          continue;
        }
        take(",");
        if (is("]"))
          continue;
        rows.back().push_back(expr());
      }
      matrixMode = old;
      e.outputs.clear();
      if (syntaxOnly)
        return Value(C(1));
      if (rows.back().empty())
        rows.pop_back();
      if (rows.empty())
        return Value(0, 0);
      int nr = 0, nc = -1;
      bool text = true, logical = true;
      for (auto& row : rows) {
        int cols = 0, h = -1;
        for (auto& x : row) {
          need(!x.transfer && !x.symbolic && x.functionBody.empty(),
               "Concatenation requires numeric or character arrays");
          cols += x.cols;
          if (h < 0)
            h = x.rows;
          need(h == x.rows, "Concatenation row mismatch");
          text = text && x.text;
          logical = logical && x.logical;
        }
        if (nc < 0)
          nc = cols;
        need(nc == cols, "Concatenation column mismatch");
        nr += h;
      }
      v = Value(nr, nc);
      v.text = text;
      v.logical = logical;
      int rr = 0;
      for (auto& row : rows) {
        int cc = 0;
        for (auto& x : row) {
          for (int r = 0; r < x.rows; ++r)
            for (int c = 0; c < x.cols; ++c) v.at(rr + r, cc + c) = x.at(r, c);
          cc += x.cols;
        }
        rr += row.front().rows;
      }
      return v;
    }
    if (std::isdigit(static_cast<unsigned char>(tok.s[0])) || tok.s[0] == '.') {
      bool imaginary = tok.s.back() == 'i' || tok.s.back() == 'j';
      std::string number = imaginary ? tok.s.substr(0, tok.s.size() - 1) : tok.s;
      char* tail = nullptr;
      float f = std::strtof(number.c_str(), &tail);
      need(tail != number.c_str() && *tail == '\0', "Invalid numeric literal");
      return Value(imaginary ? C(0, f) : C(f));
    }
    need(identifier(tok), "Unexpected token '" + tok.s + "'");
    std::string name = tok.s;
    need(name.size() <= 63, "Identifier exceeds 63 characters");
    if (take("(")) {
      std::vector<Value> args;
      std::vector<bool> colonArgs;
      bool variable = !syntaxOnly && e.vars.count(name) && e.vars.at(name).functionBody.empty();
      Value original;
      if (variable)
        original = e.vars.at(name);
      float saved = endValue;
      bool old = matrixMode;
      matrixMode = false;
      int dim = 0;
      if (!take(")")) {
        do {
          if (variable)
            endValue = dim == 0 ? original.rows : original.cols;
          if (variable && dim == 0) {
            size_t j = p;
            int balance = 0;
            bool comma = false;
            for (; j < t.size(); ++j) {
              if (t[j].string)
                continue;
              if (t[j].s == "(" || t[j].s == "[")
                ++balance;
              if (t[j].s == ")" && balance == 0)
                break;
              if (t[j].s == ")" || t[j].s == "]")
                --balance;
              if (t[j].s == "," && balance == 0)
                comma = true;
            }
            if (!comma)
              endValue = original.size();
          }
          if (take(":")) {
            Value all(syntaxOnly ? 0 : int(endValue), 1);
            for (size_t i = 0; i < all.size(); ++i) all.d[i] = float(i + 1);
            args.push_back(all);
            colonArgs.push_back(true);
          } else {
            args.push_back(expr());
            colonArgs.push_back(false);
          }
          ++dim;
        } while (take(","));
        expect(")");
      }
      endValue = saved;
      matrixMode = old;
      if (variable) {
        e.outputs.clear();
        need(args.size() == 1 || args.size() == 2, "Index needs one or two subscripts");
        auto index = [](C z, int max) {
          float x = z.real();
          need(z.imag() == 0 && x >= 1 && x <= max && x == std::floor(x), "Index out of range");
          return int(x) - 1;
        };
        if (args.size() == 1) {
          bool vectors = (original.rows == 1 || original.cols == 1) &&
                         (args[0].rows == 1 || args[0].cols == 1);
          Value positions = numericIndex(args[0], original.size());
          if (args[0].logical)
            v = vectors ? Value(original.rows == 1 ? 1 : positions.size(),
                                original.rows == 1 ? positions.size() : 1)
                        : Value(positions.size(), 1);
          else
            v = (!colonArgs[0] && vectors) ? Value(original.rows == 1 ? 1 : positions.size(),
                                                   original.rows == 1 ? positions.size() : 1)
                                           : Value(args[0].rows, args[0].cols);
          v.text = original.text;
          v.logical = original.logical;
          for (size_t i = 0; i < v.size(); ++i)
            v.d[i] = original.linear(index(positions.d[i], original.size()));
        } else {
          Value rows = numericIndex(args[0], original.rows),
                cols = numericIndex(args[1], original.cols);
          v = Value(rows.size(), cols.size());
          v.text = original.text;
          v.logical = original.logical;
          for (int r = 0; r < v.rows; ++r)
            for (int c = 0; c < v.cols; ++c)
              v.at(r, c) =
                  original.at(index(rows.d[r], original.rows), index(cols.d[c], original.cols));
        }
        return v;
      }
      return syntaxOnly ? Value(C(1)) : e.call(name, args);
    }
    if (syntaxOnly)
      return Value(C(1));
    if (name == "end") {
      need(endValue >= 0, "end is only valid inside array indexing");
      return Value(C(endValue));
    }
    if (e.vars.count(name))
      return e.vars.at(name);
    if (name == "pi")
      return Value(C(3.14159265358979323846f));
    if (name == "i" || name == "j")
      return Value(C(0, 1));
    if (name == "eps")
      return Value(C(std::numeric_limits<float>::epsilon()));
    if (name == "Inf" || name == "inf")
      return Value(C(INFINITY));
    if (name == "NaN")
      return Value(C(NAN));
    if (name == "true")
      return Value::boolean(true);
    if (name == "false")
      return Value::boolean(false);
    throw Error("Undefined variable: " + name);
  }

 public:
  Parser(Engine& engine, const std::vector<Token>& tokens, float endContext = -1)
      : e(engine), t(tokens), endValue(endContext) {}
  Value parse() {
    try {
      Value v = expr();
      need(p == t.size(), p < t.size() ? "Unexpected token: " + t[p].s : "Expression error");
      return v;
    } catch (const Error& error) {
      if (t.empty())
        throw;
      const auto& token = t[std::min(p ? p - 1 : 0, t.size() - 1)];
      throw error.located(e.sourceName, token.line, token.column);
    }
  }
};
void Engine::checkpoint() {
  need(++steps <= 200000, "Execution limit reached");
  if (tick && steps % 32 == 0)
    tick();
}
Value Engine::evaluate(const std::vector<Token>& t, float endContext) {
  return Parser(*this, t, endContext).parse();
}
Value Engine::eval(const std::string& s) {
  steps = 0;
  return evaluate(lex(s));
}
static int integer(float x, int lo = 0, int hi = 2048) {
  need(std::isfinite(x) && x >= lo && x <= hi && x == std::floor(x),
       "Integer argument out of range");
  return int(x);
}
// Text-to-number conversion accepts literals only. Never dispatch interpreter
// functions or look up variables while converting untrusted text.
static C numericText(std::string text) {
  text.erase(std::remove(text.begin(), text.end(), ','), text.end());
  const char* cursor = text.c_str();
  auto space = [&] {
    while (*cursor && std::isspace(static_cast<unsigned char>(*cursor))) ++cursor;
  };
  auto term = [&](double& number, bool& imaginary) {
    space();
    int sign = 1;
    if (*cursor == '+' || *cursor == '-') {
      if (*cursor++ == '-')
        sign = -1;
      space();
    }
    if (*cursor == '+' || *cursor == '-' || !*cursor)
      return false;
    char* finish = nullptr;
    const char* start = cursor;
    number = std::strtod(cursor, &finish);
    if (finish == cursor) {
      if (*cursor != 'i' && *cursor != 'j')
        return false;
      ++cursor;
      number = sign;
      imaginary = true;
      space();
      return true;
    }
    std::string spelling(start, size_t(finish - start));
    std::string lower = spelling;
    for (auto& c : lower) c = std::tolower(static_cast<unsigned char>(c));
    if (lower != "inf" && lower != "nan")
      for (char c : spelling)
        if (!std::isdigit(static_cast<unsigned char>(c)) && c != '.' && c != 'e' && c != 'E' &&
            c != '+' && c != '-')
          return false;
    cursor = finish;
    space();
    imaginary = *cursor == 'i' || *cursor == 'j';
    if (imaginary)
      ++cursor;
    number *= sign;
    space();
    return true;
  };
  double first = 0, second = 0;
  bool firstImaginary = false, secondImaginary = false;
  if (!term(first, firstImaginary))
    return C(NAN);
  if (!*cursor)
    return firstImaginary ? C(0, first) : C(first);
  if ((*cursor != '+' && *cursor != '-') || !term(second, secondImaginary) || *cursor ||
      firstImaginary == secondImaginary)
    return C(NAN);
  return firstImaginary ? C(second, first) : C(first, second);
}
static bool missing(C z) {
  return std::isnan(z.real()) || std::isnan(z.imag());
}
static bool orderedBefore(C left, C right, bool complexOrder) {
  bool ln = missing(left), rn = missing(right);
  if (ln != rn)
    return !ln;
  if (ln)
    return false;
  if (!complexOrder)
    return left.real() < right.real();
  double lm = std::abs(std::complex<double>(left.real(), left.imag())),
         rm = std::abs(std::complex<double>(right.real(), right.imag()));
  if (lm != rm)
    return lm < rm;
  auto angle = [](C z) {
    double a = std::arg(std::complex<double>(z.real(), z.imag()));
    return a <= -3.141592653589793 ? 3.141592653589793 : a;
  };
  return angle(left) < angle(right);
}
Value Engine::call(const std::string& n, const std::vector<Value>& a) {
  if (guard)
    guard();
  checkpoint();
  outputs.clear();
  if (vars.count(n) && !vars.at(n).functionBody.empty()) {
    Value fn = vars.at(n);
    need(fn.parameters.size() == a.size(), "Anonymous function argument count");
    need(callDepth < 4, "Function recursion limit");
    SourceScope source(sourceName, fn.closure ? fn.closure->file : sourceName);
    VariableFrame frame(vars, callDepth, !fn.closure);
    if (fn.closure)
      for (const auto& captured : fn.closure->captures) {
        if (guard)
          guard();
        vars.emplace(captured.first, captured.second);
        checkWorkspace();
      }
    for (size_t i = 0; i < a.size(); ++i) {
      if (guard)
        guard();
      vars[fn.parameters[i]] = a[i];
      checkWorkspace();
    }
    return fn.closure ? evaluate(fn.closure->tokens) : evaluate(lex(fn.functionBody));
  }

  auto arity = [&](int lo, int hi) {
    need(int(a.size()) >= lo && int(a.size()) <= hi, n + ": wrong number of arguments");
  };
  auto unary = [&](std::function<C(C)> f) {
    arity(1, 1);
    need(!a[0].transfer && a[0].functionBody.empty(), "Numeric or symbolic argument required");
    Value v = a[0];
    v.text = false;
    v.logical = false;
    if (v.symbolic)
      return symbolicValue(sym::make(n, v.symbolic));
    for (auto& x : v.d) {
      // Real arrays carry an unused zero imaginary component. Normalize its sign
      // before branch-cut functions (sqrt/angle) so -1 behaves as a MATLAB real.
      if (x.imag() == 0)
        x.imag(0);
      x = f(x);
      if (x.imag() == 0)
        x.imag(0);
    }
    return v;
  };
  if (n == "simplify" || n == "expand") {
    arity(1, 1);
    return symbolicValue(n == "expand" ? sym::expand(asSymbol(a[0]))
                                       : sym::simplify(asSymbol(a[0])));
  }
  if (n == "subs") {
    arity(3, 3);
    auto vars = sym::variables(asSymbol(a[1]));
    need(vars.size() == 1, "subs needs a single symbol");
    std::string variable = *vars.begin();
    if (a[2].symbolic)
      return symbolicValue(sym::substitute(asSymbol(a[0]), variable, a[2].symbolic));
    Value v = a[2];
    for (auto& z : v.d) {
      auto s = sym::substitute(asSymbol(a[0]), variable, sym::constant(sym::Z(z.real(), z.imag())));
      if (!sym::variables(s).empty()) {
        need(v.scalar(), "Symbolic vector substitution unsupported");
        return symbolicValue(sym::simplify(s));
      }
      auto r = sym::evaluate(s);
      z = C(r.real(), r.imag());
    }
    return v;
  }
  if (n == "diff") {
    arity(1, 3);
    if (!a[0].symbolic) {
      int order = a.size() > 1 ? integer(a[1].real(), 1, 16) : 1;
      Value v = a[0];
      for (int pass = 0; pass < order; ++pass) {
        bool row = v.rows == 1;
        Value next(row ? 1 : std::max(0, v.rows - 1), row ? std::max(0, v.cols - 1) : v.cols);
        if (row) {
          for (int i = 0; i < next.cols; ++i) next.d[i] = v.d[i + 1] - v.d[i];
        } else
          for (int r = 0; r < next.rows; ++r)
            for (int c = 0; c < next.cols; ++c) next.at(r, c) = v.at(r + 1, c) - v.at(r, c);
        v = next;
      }
      return v;
    }
    auto vars = sym::variables(a[0].symbolic);
    std::string variable = vars.empty() ? "x" : *vars.begin();
    int order = 1;
    if (a.size() > 1) {
      if (a[1].symbolic) {
        auto names = sym::variables(a[1].symbolic);
        need(names.size() == 1, "diff needs symbol");
        variable = *names.begin();
      } else
        order = integer(a[1].real(), 1, 8);
    }
    if (a.size() > 2)
      order = integer(a[2].real(), 1, 8);
    auto s = a[0].symbolic;
    for (int i = 0; i < order; ++i) s = sym::simplify(sym::derivative(s, variable));
    return symbolicValue(s);
  }
  if (n == "int") {
    arity(1, 4);
    auto vars = sym::variables(asSymbol(a[0]));
    std::string variable = vars.empty() ? "x" : *vars.begin();
    if (a.size() > 1) {
      auto names = sym::variables(asSymbol(a[1]));
      need(names.size() == 1, "int needs symbol as second argument");
      variable = *names.begin();
    }
    auto s = sym::integrate(asSymbol(a[0]), variable);
    if (a.size() == 4)
      s = sym::simplify(sym::make("-", sym::substitute(s, variable, asSymbol(a[3])),
                                  sym::substitute(s, variable, asSymbol(a[2]))));
    else
      need(a.size() < 3, "int syntax: int(f,x,a,b)");
    if (sym::variables(s).empty()) {
      auto z = sym::evaluate(s);
      return Value(C(z.real(), z.imag()));
    }
    return symbolicValue(s);
  }
  if (n == "limit") {
    arity(3, 4);
    auto names = sym::variables(asSymbol(a[1]));
    need(names.size() == 1, "limit needs a symbol");
    auto z =
        sym::limit(asSymbol(a[0]), *names.begin(), a[2].real(), a.size() == 4 ? a[3].string() : "");
    return Value(C(z.real(), z.imag()));
  }
  if (n == "symsum") {
    arity(4, 4);
    auto names = sym::variables(asSymbol(a[1]));
    need(names.size() == 1, "symsum needs a symbol");
    std::string variable = *names.begin();
    int first = integer(a[2].real(), 0, 10000);
    bool infinite = std::isinf(a[3].real());
    int last = infinite ? first + 2000 : integer(a[3].real(), 0, 10000);
    need(last - first <= 10000, "Series term limit");
    sym::Z total{};
    int small = 0;
    for (int k = first; k <= last; ++k) {
      auto term = sym::evaluate(asSymbol(a[0]), {{variable, double(k)}});
      need(std::isfinite(term.real()) && std::isfinite(term.imag()), "Non-finite series term");
      total += term;
      checkpoint();
      if (infinite) {
        if (std::abs(term) < 1e-10 * (1 + std::abs(total)))
          ++small;
        else
          small = 0;
        if (small >= 8)
          return Value(C(total.real(), total.imag()));
      }
    }
    need(!infinite, "Infinite series did not converge within 2000 terms");
    return Value(C(total.real(), total.imag()));
  }
  if (n == "solve") {
    arity(1, 4);
    auto s = asSymbol(a[0]);
    auto names = sym::variables(s);
    need(!names.empty(), "solve needs a symbolic equation");
    std::string variable = *names.begin();
    if (a.size() == 2) {
      auto v = sym::variables(asSymbol(a[1]));
      need(v.size() == 1, "solve variable required");
      variable = *v.begin();
    }
    if (a.size() == 4) {
      auto vx = sym::variables(asSymbol(a[2])), vy = sym::variables(asSymbol(a[3]));
      need(vx.size() == 1 && vy.size() == 1, "solve needs two symbols");
      std::string x = *vx.begin(), y = *vy.begin();
      auto linear = asSymbol(a[1]);
      auto coefficient = sym::simplify(sym::derivative(linear, y));
      need(!sym::depends(coefficient, x) && !sym::depends(coefficient, y),
           "Second solve equation must be linear in second variable");
      auto zero = sym::simplify(sym::substitute(linear, y, sym::constant(0)));
      auto yexpr = sym::make("/", sym::make("*", sym::constant(-1), zero), coefficient);
      Value xs = call("solve", {symbolicValue(sym::substitute(s, y, yexpr)), a[2]}),
            ys(xs.rows, xs.cols);
      for (size_t i = 0; i < xs.size(); ++i) {
        auto z = sym::evaluate(yexpr, {{x, sym::Z(xs.d[i].real(), xs.d[i].imag())}});
        ys.d[i] = C(z.real(), z.imag());
      }
      outputs = {xs, ys};
      return xs;
    }
    try {
      auto coefficients = sym::polynomial(sym::simplify(s), variable);
      Value c(1, coefficients.size());
      for (size_t i = 0; i < c.size(); ++i)
        c.d[i] = C(coefficients[i].real(), coefficients[i].imag());
      return call("roots", {c});
    } catch (const Error&) {
    }
    auto derivative = sym::derivative(s, variable);
    sym::Z x(0.5);
    bool converged = false;
    for (int i = 0; i < 60; ++i) {
      auto f = sym::evaluate(s, {{variable, x}}), d = sym::evaluate(derivative, {{variable, x}});
      need(std::abs(d) > 1e-12, "solve derivative zero");
      auto change = f / d;
      x -= change;
      checkpoint();
      if (std::abs(change) < 1e-10) {
        converged = true;
        break;
      }
    }
    need(converged, "solve did not converge");
    return Value(C(x.real(), x.imag()));
  }

  if (n == "sin")
    return unary([](C x) { return std::sin(x); });
  if (n == "cos")
    return unary([](C x) { return std::cos(x); });
  if (n == "tan")
    return unary([](C x) { return std::tan(x); });
  if (n == "exp")
    return unary([](C x) { return std::exp(x); });
  if (n == "sqrt")
    return unary([](C x) { return std::sqrt(x); });
  if (n == "log")
    return unary([](C x) { return std::log(x); });
  if (n == "log10")
    return unary([](C x) { return std::log10(x); });
  if (n == "abs")
    return unary([](C x) { return C(std::abs(x)); });
  if (n == "angle")
    return unary([](C x) { return C(std::arg(x)); });
  if (n == "real")
    return unary([](C x) { return C(x.real()); });
  if (n == "imag")
    return unary([](C x) { return C(x.imag()); });
  if (n == "conj")
    return unary([](C x) { return std::conj(x); });
  if (n == "round")
    return unary([](C x) { return C(std::round(x.real()), std::round(x.imag())); });
  if (n == "floor")
    return unary([](C x) { return C(std::floor(x.real()), std::floor(x.imag())); });
  if (n == "ceil")
    return unary([](C x) { return C(std::ceil(x.real()), std::ceil(x.imag())); });
  if (n == "fix")
    return unary([](C x) { return C(std::trunc(x.real()), std::trunc(x.imag())); });
  if (n == "complex") {
    arity(1, 2);
    if (a.size() == 1)
      return a[0];
    return binary("+", a[0], binary(".*", Value(C(0, 1)), a[1]));
  }
  if (n == "zeros" || n == "ones" || n == "eye" || n == "rand") {
    arity(1, 2);
    int r, c;
    if (a.size() == 1 && a[0].size() == 2) {
      r = integer(a[0].d[0].real());
      c = integer(a[0].d[1].real());
    } else {
      r = integer(a[0].real());
      c = a.size() == 2 ? integer(a[1].real()) : r;
    }
    Value v(r, c, n == "ones" ? C(1) : C{});
    if (n == "eye")
      for (int i = 0; i < std::min(r, c); ++i) v.at(i, i) = 1;
    if (n == "rand")
      for (auto& x : v.d) x = float(std::rand()) / RAND_MAX;
    return v;
  }
  if (n == "linspace") {
    arity(2, 3);
    int count = a.size() == 3 ? integer(a[2].real()) : 100;
    Value v(1, count);
    for (int i = 0; i < count; ++i)
      if (count == 1 || i == count - 1)
        v.d[i] = a[1].one();
      else {
        auto start = a[0].one(), end = a[1].one();
        double fraction = double(i) / (count - 1);
        v.d[i] = C(double(start.real()) * (1 - fraction) + double(end.real()) * fraction,
                   double(start.imag()) * (1 - fraction) + double(end.imag()) * fraction);
      }
    return v;
  }
  if (n == "size") {
    arity(1, 2);
    if (a.size() == 2)
      return Value(C(integer(a[1].real(), 1, 2) == 1 ? a[0].rows : a[0].cols));
    Value v(1, 2);
    v.d = {C(a[0].rows), C(a[0].cols)};
    outputs = {Value(C(a[0].rows)), Value(C(a[0].cols))};
    return v;
  }
  if (n == "length" || n == "numel") {
    arity(1, 1);
    return Value(C(n == "numel" ? a[0].size() : std::max(a[0].rows, a[0].cols)));
  }
  if (n == "reshape") {
    arity(3, 3);
    need(!a[0].transfer && !a[0].symbolic && a[0].functionBody.empty(),
         "reshape requires numeric or character arrays");
    int r = integer(a[1].real()), c = integer(a[2].real());
    need(size_t(r) * c == a[0].size(), "reshape: element count differs");
    Value v(r, c);
    for (size_t i = 0; i < v.size(); ++i) v.at(i % r, i / r) = a[0].linear(i);
    v.text = a[0].text;
    v.logical = a[0].logical;
    return v;
  }
  if (n == "sum" || n == "mean" || n == "max" || n == "min" || n == "median" || n == "std" ||
      n == "sort" || n == "any" || n == "all") {
    arity(1, (n == "std" || n == "sort" || n == "min" || n == "max") ? 3 : 2);
    need(!a[0].transfer && !a[0].symbolic && a[0].functionBody.empty(),
         "Reduction requires numeric or character arrays");
    if ((n == "max" || n == "min") && a.size() == 2 && a[1].size()) {
      Value v = binary("+", a[0], a[1]);  // Validate dimensions and determine scalar expansion.
      v.logical = a[0].logical && a[1].logical;
      bool complexOrder =
          std::any_of(a[0].d.begin(), a[0].d.end(), [](C z) { return z.imag() != 0; }) ||
          std::any_of(a[1].d.begin(), a[1].d.end(), [](C z) { return z.imag() != 0; });
      for (size_t i = 0; i < v.size(); ++i) {
        C left = a[0].d[a[0].scalar() ? 0 : i], right = a[1].d[a[1].scalar() ? 0 : i];
        if (missing(left))
          v.d[i] = right;
        else if (missing(right))
          v.d[i] = left;
        else {
          bool less = orderedBefore(left, right, complexOrder);
          v.d[i] = (n == "min" ? less : !less) ? left : right;
        }
      }
      return v;
    }
    int dim = a[0].rows == 1 ? 2 : 1, normalization = 0;
    bool descend = false;
    auto direction = [&](const Value& value) {
      std::string mode = value.string();
      need(mode == "ascend" || mode == "descend", "sort direction must be ascend or descend");
      descend = mode == "descend";
    };
    if (n == "std") {
      if (a.size() > 1 && a[1].size())
        normalization = integer(a[1].real(), 0, 1);
      if (a.size() > 2)
        dim = integer(a[2].real(), 1, 2);
    } else if (n == "min" || n == "max") {
      if (a.size() > 2) {
        need(a[1].size() == 0, "Reduction dimension requires an empty second argument");
        dim = integer(a[2].real(), 1, 2);
      }
    } else if (n == "sort") {
      if (a.size() > 1) {
        if (a[1].text)
          direction(a[1]);
        else if (a[1].size())
          dim = integer(a[1].real(), 1, 2);
      }
      if (a.size() > 2) {
        need(!a[1].text, "sort dimension must precede direction");
        direction(a[2]);
      }
    } else if (a.size() > 1)
      dim = integer(a[1].real(), 1, 2);
    if (a.size() == 1 && a[0].rows == 0 && a[0].cols == 0) {
      if (n == "sum")
        return Value(C(0));
      if (n == "any" || n == "all")
        return Value::boolean(n == "all");
      if (n == "mean" || n == "median" || n == "std")
        return Value(C(NAN));
    }
    int count = dim == 1 ? a[0].rows : a[0].cols, groups = dim == 1 ? a[0].cols : a[0].rows;
    if (count == 0 && (n == "min" || n == "max"))
      return a[0];
    Value v = n == "sort" ? a[0] : Value(dim == 1 ? 1 : groups, dim == 1 ? groups : 1);
    if (n == "any" || n == "all" || ((n == "min" || n == "max") && a[0].logical))
      v.logical = true;
    for (int g = 0; g < groups; ++g) {
      std::vector<C> x;
      for (int k = 0; k < count; ++k) x.push_back(dim == 1 ? a[0].at(k, g) : a[0].at(g, k));
      if (n == "sort" || n == "min" || n == "max" || n == "median") {
        bool complexOrder =
            std::any_of(a[0].d.begin(), a[0].d.end(), [](C z) { return z.imag() != 0; });
        std::sort(x.begin(), x.end(), [complexOrder](C left, C right) {
          return orderedBefore(left, right, complexOrder);
        });
      }
      C z{};
      if (n == "sort") {
        if (descend)
          std::reverse(x.begin(), x.end());
        for (int k = 0; k < count; ++k) (dim == 1 ? v.at(k, g) : v.at(g, k)) = x[k];
        continue;
      }
      if (n == "sum" || n == "mean" || n == "std") {
        std::complex<double> accumulated{};
        for (auto q : x) accumulated += std::complex<double>(q.real(), q.imag());
        if (n == "mean" || n == "std")
          accumulated /= double(count ? count : 1);
        if (n == "std") {
          double variance = 0;
          for (auto q : x)
            variance += std::norm(std::complex<double>(q.real(), q.imag()) - accumulated);
          z = C(std::sqrt(variance / std::max(1, count - (normalization == 0 ? 1 : 0))));
        } else
          z = C(accumulated.real(), accumulated.imag());
        if (count == 0 && n != "sum")
          z = C(NAN);
      } else if (n == "any") {
        for (auto q : x)
          if (q != C{})
            z = 1;
      } else if (n == "all") {
        z = 1;
        for (auto q : x)
          if (q == C{})
            z = 0;
      } else {
        if (count == 0) {
          v.d[g] = C(NAN);
          continue;
        }
        if (n == "min" || n == "max") {
          auto finish = std::find_if(x.begin(), x.end(), [](C value) { return missing(value); });
          z = finish == x.begin() ? C(NAN) : n == "min" ? x.front() : *(finish - 1);
        }
        if (n == "median") {
          if (missing(x.back()))
            z = C(NAN);
          else if (count % 2)
            z = x[count / 2];
          else {
            C left = x[count / 2 - 1], right = x[count / 2];
            z = C((double(left.real()) + right.real()) / 2,
                  (double(left.imag()) + right.imag()) / 2);
          }
        }
      }
      v.d[g] = z;
    }
    return v;
  }
  if (n == "diag") {
    arity(1, 2);
    int k = a.size() > 1 ? integer(std::abs(a[1].real()), 0, 100) : 0;
    bool neg = a.size() > 1 && a[1].real() < 0;
    if (a[0].rows == 1 || a[0].cols == 1) {
      Value v(a[0].size() + k, a[0].size() + k);
      v.logical = a[0].logical;
      for (size_t i = 0; i < a[0].size(); ++i)
        v.at(i + (neg ? k : 0), i + (neg ? 0 : k)) = a[0].d[i];
      return v;
    }
    int len = std::min(a[0].rows - (neg ? k : 0), a[0].cols - (neg ? 0 : k));
    Value v(std::max(0, len), 1);
    v.logical = a[0].logical;
    for (int i = 0; i < len; ++i) v.d[i] = a[0].at(i + (neg ? k : 0), i + (neg ? 0 : k));
    return v;
  }
  if (n == "tril" || n == "triu") {
    arity(1, 1);
    Value v = a[0];
    for (int r = 0; r < v.rows; ++r)
      for (int c = 0; c < v.cols; ++c)
        if (n == "tril" ? c > r : r > c)
          v.at(r, c) = 0;
    return v;
  }
  if (n == "inv") {
    arity(1, 1);
    Value eye(a[0].rows, a[0].rows);
    for (int i = 0; i < eye.rows; ++i) eye.at(i, i) = 1;
    return solve(a[0], eye);
  }
  if (n == "fliplr" || n == "flipud") {
    arity(1, 1);
    Value v = a[0];
    for (int r = 0; r < v.rows; ++r)
      for (int c = 0; c < v.cols; ++c)
        v.at(r, c) =
            a[0].at(n == "flipud" ? v.rows - 1 - r : r, n == "fliplr" ? v.cols - 1 - c : c);
    return v;
  }
  if (n == "not") {
    Value v = unary([](C x) { return C(x == C{} ? 1 : 0); });
    v.logical = true;
    return v;
  }
  if (n == "and" || n == "or" || n == "xor") {
    arity(2, 2);
    if (n == "and" || n == "or")
      return binary(n == "and" ? "&" : "|", a[0], a[1]);
    Value left = a[0], right = a[1];
    for (auto& z : left.d) z = C(z != C{} ? 1 : 0);
    for (auto& z : right.d) z = C(z != C{} ? 1 : 0);
    return binary("~=", left, right);
  }
  if (n == "bitand" || n == "bitor" || n == "bitxor") {
    arity(2, 2);
    Value v = binary("+", a[0], a[1]);
    for (size_t i = 0; i < v.size(); ++i) {
      C x = a[0].d[a[0].scalar() ? 0 : i], y = a[1].d[a[1].scalar() ? 0 : i];
      need(x.imag() == 0 && y.imag() == 0, "Bit operations need real integers");
      unsigned ix = integer(x.real(), 0, 16777215), iy = integer(y.real(), 0, 16777215);
      v.d[i] = float(n == "bitand" ? ix & iy : n == "bitor" ? ix | iy : ix ^ iy);
    }
    return v;
  }
  if (n == "mod" || n == "rem") {
    arity(2, 2);
    Value v = binary("./", a[0], a[1]);
    for (auto& x : v.d) x = n == "mod" ? std::floor(x.real()) : std::trunc(x.real());
    return binary("-", a[0], binary(".*", v, a[1]));
  }
  if (n == "conv") {
    arity(2, 2);
    need(a[0].size() && a[1].size(), "conv: empty input");
    Value v(1, a[0].size() + a[1].size() - 1);
    for (size_t i = 0; i < a[0].size(); ++i) {
      for (size_t j = 0; j < a[1].size(); ++j) v.d[i + j] += a[0].d[i] * a[1].d[j];
      checkpoint();
    }
    return v;
  }
  if (n == "fft" || n == "ifft") {
    arity(1, 2);
    need(a[0].rows == 1 || a[0].cols == 1, "FFT supports vectors");
    int count = a.size() == 2 ? integer(a[1].real(), 1) : a[0].size();
    need(count > 0, "FFT input empty");
    Value v(a[0].rows == 1 ? 1 : count, a[0].rows == 1 ? count : 1);
    bool inverse = n == "ifft";
    if ((count & (count - 1)) == 0) {
      for (int i = 0; i < std::min(count, int(a[0].size())); ++i) v.d[i] = a[0].d[i];
      for (int i = 1, j = 0; i < count; ++i) {
        int bit = count >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j)
          std::swap(v.d[i], v.d[j]);
      }
      for (int length = 2; length <= count; length <<= 1) {
        for (int base = 0; base < count; base += length) {
          for (int j = 0; j < length / 2; ++j) {
            double angle = (inverse ? 1 : -1) * 6.283185307179586 * j / length;
            C w(std::cos(angle), std::sin(angle));
            C even = v.d[base + j], odd = w * v.d[base + j + length / 2];
            v.d[base + j] = even + odd;
            v.d[base + j + length / 2] = even - odd;
            if ((j & 31) == 0)
              checkpoint();
          }
        }
      }
      if (inverse)
        for (auto& z : v.d) z /= float(count);
    } else {
      for (int k = 0; k < count; ++k) {
        std::complex<double> z{};
        for (int j = 0; j < std::min(count, int(a[0].size())); ++j) {
          double angle = (inverse ? 1 : -1) * 6.283185307179586 * k * j / count;
          z += std::complex<double>(a[0].d[j].real(), a[0].d[j].imag()) *
               std::complex<double>(std::cos(angle), std::sin(angle));
          if ((j & 31) == 0)
            checkpoint();
        }
        if (inverse)
          z /= double(count);
        v.d[k] = C(z.real(), z.imag());
      }
    }
    return v;
  }
  if (n == "filter") {
    arity(3, 3);
    need(a[0].size() && a[1].size() && a[1].d[0] != C{}, "filter: invalid coefficients");
    Value y(a[2].rows, a[2].cols);
    for (size_t k = 0; k < y.size(); ++k) {
      C v{};
      for (size_t j = 0; j < a[0].size() && j <= k; ++j) v += a[0].d[j] * a[2].d[k - j];
      for (size_t j = 1; j < a[1].size() && j <= k; ++j) v -= a[1].d[j] * y.d[k - j];
      y.d[k] = v / a[1].d[0];
      need(std::isfinite(y.d[k].real()) && std::isfinite(y.d[k].imag()),
           "filter overflow or nonfinite input");
      checkpoint();
    }
    return y;
  }
  if (n == "tf") {
    arity(2, 2);
    need(a[0].size() && a[1].size() && a[1].d[0] != C{}, "tf: invalid coefficients");
    need(a[0].size() <= a[1].size() && a[1].size() <= 9,
         "tf requires proper SISO transfer, order <=8");
    Value v;
    v.transfer = true;
    for (auto z : a[0].d) {
      need(z.imag() == 0 && std::isfinite(z.real()), "Finite real coefficients required");
      v.num.push_back(z.real());
    }
    for (auto z : a[1].d) {
      need(z.imag() == 0 && std::isfinite(z.real()), "Finite real coefficients required");
      v.den.push_back(z.real());
    }
    return v;
  }
  if (n == "step") {
    arity(1, 2);
    need(a[0].transfer, "step expects tf(num,den)");
    Value times =
        a.size() == 2 ? a[1] : call("linspace", {Value(C(0)), Value(C(10)), Value(C(201))});
    if (times.scalar())
      times = call("linspace", {Value(C(0)), times, Value(C(201))});
    for (auto time : times.d)
      need(time.imag() == 0 && std::isfinite(time.real()), "step requires finite real times");
    need(times.size() > 0 && times.d[0].real() == 0, "step time must start at zero");
    int order = a[0].den.size() - 1;
    float a0 = a[0].den[0];
    std::vector<float> den = a[0].den, b(order + 1, 0), state(order, 0);
    for (auto& v : den) v /= a0;
    int offset = b.size() - a[0].num.size();
    for (size_t k = 0; k < a[0].num.size(); ++k) b[k + offset] = a[0].num[k] / a0;
    Value y(times.rows, times.cols);
    auto deriv = [&](const std::vector<float>& x) {
      std::vector<float> d(order);
      for (int i = 0; i < order - 1; ++i) d[i] = x[i + 1];
      if (order) {
        d[order - 1] = 1;
        for (int i = 0; i < order; ++i) d[order - 1] -= den[order - i] * x[i];
      }
      return d;
    };
    for (size_t k = 0; k < times.size(); ++k) {
      if (k) {
        float dt = times.d[k].real() - times.d[k - 1].real();
        need(dt > 0 && std::isfinite(dt), "step time must increase");
        float scale = 1;
        for (auto z : den) scale = std::max(scale, std::abs(z));
        double requested = std::ceil(double(dt) * double(scale) * 10.0);
        need(std::isfinite(requested) && requested <= 2000, "step interval too large for system");
        int sub = std::max(1, int(requested));
        float h = dt / sub;
        for (int q = 0; q < sub; ++q) {
          auto k1 = deriv(state), tmp = state;
          for (int i = 0; i < order; ++i) tmp[i] = state[i] + h * k1[i] / 2;
          auto k2 = deriv(tmp);
          for (int i = 0; i < order; ++i) tmp[i] = state[i] + h * k2[i] / 2;
          auto k3 = deriv(tmp);
          for (int i = 0; i < order; ++i) tmp[i] = state[i] + h * k3[i];
          auto k4 = deriv(tmp);
          for (int i = 0; i < order; ++i)
            state[i] += h * (k1[i] + 2 * k2[i] + 2 * k3[i] + k4[i]) / 6;
          checkpoint();
        }
      }
      float z = b[0];
      for (int i = 0; i < order; ++i) z += (b[order - i] - b[0] * den[order - i]) * state[i];
      need(std::isfinite(z), "step response overflow");
      y.d[k] = z;
    }
    outputs = {y, transpose(times, false)};
    return y;
  }
  if (n == "roots") {
    arity(1, 1);
    int count = a[0].size() - 1;
    need(count >= 1 && count <= 12 && a[0].d[0] != C{}, "roots: degree 1..12");
    Value v(count, 1);
    float radius = 1;
    for (size_t i = 1; i < a[0].size(); ++i)
      radius = std::max(radius, 1 + std::abs(a[0].d[i] / a[0].d[0]));
    for (int i = 0; i < count; ++i) v.d[i] = std::polar(radius, 6.2831853f * i / count + 0.13f);
    for (int pass = 0; pass < 150; ++pass) {
      float err = 0;
      for (int i = 0; i < count; ++i) {
        C z = a[0].d[0];
        for (size_t j = 1; j < a[0].size(); ++j) z = z * v.d[i] + a[0].d[j];
        C d = a[0].d[0];
        for (int j = 0; j < count; ++j)
          if (i != j)
            d *= v.d[i] - v.d[j];
        if (std::abs(d) < 1e-20f)
          d = C(1e-20f);
        C change = z / d;
        v.d[i] -= change;
        err = std::max(err, std::abs(change));
      }
      checkpoint();
      if (err < 1e-5f)
        break;
    }
    for (auto root : v.d) {
      std::complex<double> z(root.real(), root.imag()), value{};
      double scale = 0;
      for (auto coefficient : a[0].d) {
        value = value * z + std::complex<double>(coefficient.real(), coefficient.imag());
        scale = scale * std::abs(z) + std::abs(coefficient);
      }
      need(std::isfinite(std::abs(value)) && std::abs(value) <= 2e-5 * std::max(scale, 1e-30),
           "roots did not converge reliably; rescale polynomial or use lower degree");
    }
    return v;
  }
  if (n == "polyval") {
    arity(2, 2);
    Value v = a[1];
    for (auto& x : v.d) {
      C z{};
      for (auto c : a[0].d) z = z * x + c;
      x = z;
    }
    return v;
  }
  if (n == "double" || n == "char") {
    arity(1, 1);
    if (a[0].symbolic)
      return Value(a[0].one());
    Value v = a[0];
    v.text = n == "char";
    v.logical = false;
    if (v.text)
      for (auto z : v.d) (void)character(z);
    return v;
  }
  if (n == "upper" || n == "lower") {
    arity(1, 1);
    Value v = a[0];
    v.text = true;
    v.logical = false;
    for (auto& x : v.d)
      x = float(n == "upper" ? std::toupper(character(x)) : std::tolower(character(x)));
    return v;
  }
  if (n == "strcat") {
    std::string s;
    for (auto& v : a) {
      std::string part = v.string();
      while (!part.empty() && part.back() == ' ') part.pop_back();
      s += part;
    }
    return Value::str(s);
  }
  if (n == "num2str") {
    arity(1, 2);
    return Value::str(format(a[0]));
  }
  if (n == "str2double") {
    arity(1, 1);
    need(a[0].text, "str2double requires character text");
    return Value(a[0].rows > 1 ? C(NAN) : numericText(a[0].string()));
  }
  if (n == "str2num") {
    arity(1, 1);
    return evaluate(lex(a[0].string()));
  }
  if (n == "dec2bin" || n == "dec2hex" || n == "dec2base") {
    arity(n == "dec2base" ? 2 : 1, n == "dec2base" ? 3 : 2);
    int base = n == "dec2bin" ? 2 : n == "dec2hex" ? 16 : integer(a[1].real(), 2, 36);
    int minwidth = a.size() > size_t(n == "dec2base" ? 2 : 1) ? integer(a.back().real(), 0, 32) : 0;
    std::vector<std::string> lines;
    int width = minwidth;
    for (auto z : a[0].d) {
      need(z.imag() == 0 && z.real() >= 0 && z.real() <= 16777215 &&
               z.real() == std::floor(z.real()),
           "Base conversion expects integer 0..16777215");
      unsigned x = z.real();
      std::string s;
      do {
        s = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"[x % base] + s;
        x /= base;
      } while (x);
      width = std::max(width, int(s.size()));
      lines.push_back(s);
    }
    Value v(lines.size(), width);
    v.text = true;
    for (int r = 0; r < v.rows; ++r) {
      std::string s(width - lines[r].size(), '0');
      s += lines[r];
      for (int c = 0; c < width; ++c) v.at(r, c) = float(s[c]);
    }
    return v;
  }
  if (n == "bin2dec" || n == "hex2dec" || n == "base2dec") {
    arity(n == "base2dec" ? 2 : 1, n == "base2dec" ? 2 : 1);
    int base = n == "bin2dec" ? 2 : n == "hex2dec" ? 16 : integer(a[1].real(), 2, 36);
    Value v(a[0].rows, 1);
    for (int r = 0; r < a[0].rows; ++r) {
      float z = 0;
      for (int c = 0; c < a[0].cols; ++c) {
        int ch = std::toupper(character(a[0].at(r, c))),
            digit = ch >= 'A' ? ch - 'A' + 10 : ch - '0';
        need(digit >= 0 && digit < base, "Invalid base digit");
        z = z * base + digit;
      }
      v.d[r] = z;
    }
    return v;
  }
  if (n == "disp") {
    arity(1, 1);
    if (output)
      output(format(a[0]) + "\n");
    return Value();
  }
  if (n == "fprintf") {
    arity(1, 20);
    need(a[0].text, "fprintf format must be text");
    std::string f = a[0].string(), s;
    size_t arg = 1, element = 0;
    for (size_t i = 0; i < f.size(); ++i) {
      if (f[i] == '\\' && i + 1 < f.size()) {
        char c = f[++i];
        s += c == 'n' ? '\n' : c == 't' ? '\t' : c;
        continue;
      }
      if (f[i] != '%') {
        s += f[i];
        continue;
      }
      size_t start = i;
      if (i + 1 < f.size() && f[i + 1] == '%') {
        s += '%';
        ++i;
        continue;
      }
      ++i;
      while (i < f.size() && (std::isdigit(static_cast<unsigned char>(f[i])) || f[i] == '.' ||
                              f[i] == '-' || f[i] == '+'))
        ++i;
      need(i < f.size(), "Invalid fprintf format");
      while (arg < a.size() && element >= a[arg].size()) {
        ++arg;
        element = 0;
      }
      need(arg < a.size(), "Not enough fprintf values");
      char conv = f[i];
      need(conv == 'f' || conv == 'g' || conv == 'e' || conv == 'd' || conv == 's',
           "Unsupported fprintf format");
      std::string spec = f.substr(start, i - start + 1);
      need(spec.size() < 12, "Format too long");
      int field = 0;
      for (char ch : spec) {
        if (std::isdigit(static_cast<unsigned char>(ch))) {
          field = field * 10 + (ch - '0');
          need(field <= 80, "fprintf width/precision limit: 80");
        } else
          field = 0;
      }
      char buf[256];
      if (conv == 's') {
        snprintf(buf, sizeof buf, "%s", a[arg].string().c_str());
        element = a[arg].size();
      } else if (conv == 'd') {
        C z = a[arg].d[element++];
        double value = z.real();
        need(z.imag() == 0 && std::isfinite(value) && value >= std::numeric_limits<int>::min() &&
                 value <= std::numeric_limits<int>::max(),
             "fprintf integer out of range");
        snprintf(buf, sizeof buf, spec.c_str(), int(value));
      } else
        snprintf(buf, sizeof buf, spec.c_str(), double(a[arg].d[element++].real()));
      s += buf;
      need(s.size() < 4096, "Output limit");
    }
    if (output)
      output(s);
    return Value(C(s.size()));
  }
  if (n == "input") {
    arity(1, 2);
    need(bool(input), "Interactive input unavailable");
    Value v = input(a[0].string());
    return v;
  }
  if (n == "assert") {
    arity(1, 2);
    need(a[0].truth(), a.size() > 1 ? a[1].string() : "Assertion failed");
    return Value();
  }
  if (n == "plot" || n == "stem") {
    arity(1, 18);
    if (!plot.hold)
      plot.curves.clear();
    size_t p = 0;
    while (p < a.size()) {
      need(!a[p].text, "plot expects numeric vectors");
      Value x, y;
      std::string style;
      if (p + 1 < a.size() && !a[p + 1].text) {
        x = a[p++];
        y = a[p++];
        need(x.size() == y.size(), "Plot lengths differ");
      } else {
        y = a[p++];
        x = Value(y.rows, y.cols);
        for (size_t i = 0; i < x.size(); ++i) x.d[i] = float(i + 1);
      }
      if (p < a.size() && a[p].text)
        style = a[p++].string();
      need(plot.curves.size() < 8, "Plot limit: 8 curves");
      Curve c;
      c.stem = n == "stem";
      c.style = style;
      for (size_t i = 0; i < y.size(); ++i) {
        c.x.push_back(x.d[i].real());
        c.y.push_back(y.d[i].real());
      }
      need(plot.points() + c.x.size() <= 8192, "Figure point limit: 8192");
      plot.curves.push_back(std::move(c));
    }
    return Value();
  }
  if (n == "title" || n == "xlabel" || n == "ylabel") {
    arity(1, 1);
    (n == "title" ? plot.title : n == "xlabel" ? plot.xlabel : plot.ylabel) = a[0].string();
    return Value();
  }
  if (n == "hold" || n == "grid") {
    arity(1, 1);
    (n == "hold" ? plot.hold : plot.grid) = a[0].text ? a[0].string() == "on" : a[0].truth();
    return Value();
  }
  if (n == "figure" || n == "clf") {
    arity(0, 1);
    plot.clear();
    plot.hold = false;
    return Value();
  }
  if (n == "axis") {
    arity(1, 1);
    if (a[0].text) {
      plot.manual = false;
      return Value();
    }
    need(a[0].size() == 4, "axis needs [xmin xmax ymin ymax]");
    for (auto z : a[0].d)
      need(z.imag() == 0 && std::isfinite(z.real()), "Axis bounds must be finite real numbers");
    need(a[0].d[1].real() > a[0].d[0].real() && a[0].d[3].real() > a[0].d[2].real(),
         "Invalid axis bounds");
    plot.xmin = a[0].d[0].real();
    plot.xmax = a[0].d[1].real();
    plot.ymin = a[0].d[2].real();
    plot.ymax = a[0].d[3].real();
    need(plot.xmax > plot.xmin && plot.ymax > plot.ymin, "Invalid axis bounds");
    plot.manual = true;
    return Value();
  }
  if (n == "legend") {
    arity(1, 8);
    plot.legend.clear();
    for (const auto& label : a) plot.legend.push_back(label.string());
    return Value();
  }
  if (n == "subplot") {
    arity(3, 3);
    std::vector<int> indices;
    for (auto z : a[2].d) indices.push_back(integer(z.real(), 1, 4));
    plot.subplot(integer(a[0].real(), 1, 4), integer(a[1].real(), 1, 4), indices);
    return Value();
  }
  if (n == "clc")
    return Value();
  if (readFile) {
    std::string source = readFile(n + ".m");
    if (!source.empty()) {
      need(callDepth < 4, "Function recursion limit");
      SourceScope sourceScope(sourceName, n + ".m");
      auto st = statements(source);
      need(!st.empty() && !st[0].t[0].string && st[0].t[0].s == "function",
           "Not a function file: " + n);
      const auto& h = st[0].t;
      auto signature = [&](bool valid, const std::string& reason) {
        if (!valid)
          throw Error(reason, sourceName, h[0].line, h[0].column);
      };
      auto nameToken = [](const Token& token) { return identifier(token) && token.s.size() <= 63; };
      size_t eq = 1;
      for (; eq < h.size() && (h[eq].string || h[eq].s != "="); ++eq) {
      }
      signature(eq < h.size(), "Function needs named output");
      std::vector<std::string> names, params;
      if (eq == 2 && nameToken(h[1]))
        names.push_back(h[1].s);
      else {
        signature(
            eq > 3 && !h[1].string && h[1].s == "[" && !h[eq - 1].string && h[eq - 1].s == "]",
            "Invalid function output list");
        for (size_t i = 2; i + 1 < eq; ++i) {
          if (!h[i].string && h[i].s == ",") {
            signature(i > 2 && nameToken(h[i - 1]) && i + 2 < eq && nameToken(h[i + 1]),
                      "Invalid function output list");
            continue;
          }
          signature(nameToken(h[i]), "Invalid function output name");
          signature(std::find(names.begin(), names.end(), h[i].s) == names.end(),
                    "Duplicate function output");
          names.push_back(h[i].s);
        }
      }
      signature(!names.empty(), "Function needs named output");
      size_t cursor = eq + 1;
      signature(cursor < h.size() && nameToken(h[cursor]), "Invalid function name");
      ++cursor;
      if (cursor < h.size()) {
        signature(!h[cursor].string && h[cursor].s == "(", "Invalid function parameter list");
        ++cursor;
        if (cursor < h.size() && !h[cursor].string && h[cursor].s == ")")
          ++cursor;
        else
          for (;;) {
            signature(cursor < h.size() && nameToken(h[cursor]), "Invalid function parameter name");
            signature(std::find(params.begin(), params.end(), h[cursor].s) == params.end(),
                      "Duplicate function parameter");
            params.push_back(h[cursor++].s);
            signature(cursor < h.size(), "Unclosed function parameter list");
            if (!h[cursor].string && h[cursor].s == ")") {
              ++cursor;
              break;
            }
            signature(!h[cursor].string && h[cursor].s == ",",
                      "Invalid function parameter separator");
            ++cursor;
          }
      }
      signature(cursor == h.size(), "Unexpected tokens in function declaration");
      need(params.size() == a.size(), "Function input count mismatch");
      std::vector<Value> result;
      {
        VariableFrame frame(vars, callDepth, false);
        try {
          for (size_t i = 0; i < a.size(); ++i) {
            if (guard)
              guard();
            vars[params[i]] = a[i];
            checkWorkspace();
          }
          size_t last = st.size();
          int blocks = 0;
          for (size_t k = 1; k < st.size(); ++k) {
            if (st[k].t[0].string)
              continue;
            const auto& command = st[k].t[0].s;
            if (command == "for" || command == "while" || command == "if")
              ++blocks;
            if (command == "end") {
              if (blocks == 0) {
                last = k;
                break;
              }
              --blocks;
            }
          }
          execute(st, 1, last);
          for (auto& name : names) {
            need(vars.count(name), "Function output not assigned");
            result.push_back(vars.at(name));
          }
        } catch (const Error& error) {
          throw error.located(sourceName, h[0].line, h[0].column);
        }
      }
      outputs = result;
      return result.empty() ? Value() : result[0];
    }
  }
  throw Error("Unsupported function: " + n);
}
std::vector<Engine::Stmt> Engine::statements(const std::string& source) {
  std::vector<Token> t;
  try {
    t = lex(source);
  } catch (const Error& error) {
    throw error.located(sourceName, 1, 1);
  }
  std::vector<Stmt> s;
  Stmt current;
  int bracket = 0, paren = 0;
  for (auto tok : t) {
    if (tok.s == "[" && !tok.string)
      ++bracket;
    if (tok.s == "]" && !tok.string)
      --bracket;
    if (tok.s == "(" && !tok.string)
      ++paren;
    if (tok.s == ")" && !tok.string)
      --paren;
    if (bracket < 0 || paren < 0)
      throw Error("Unmatched delimiter", sourceName, tok.line, tok.column);
    bool separator = !tok.string && bracket == 0 && paren == 0 &&
                     (tok.s == ";" || tok.s == "\n" || tok.s == ",");
    if (separator) {
      if (current.t.size()) {
        current.quiet = tok.s == ";";
        s.push_back(std::move(current));
        current = Stmt{};
      }
    } else if (tok.s != "\n" || bracket > 0)
      current.t.push_back(tok);
  }
  if (bracket || paren) {
    auto token = t.empty() ? Token{} : t.back();
    throw Error("Unclosed delimiter", sourceName, token.line, token.column);
  }
  if (current.t.size())
    s.push_back(std::move(current));
  return s;
}
void Engine::assign(const std::vector<Token>& lhs, const Value& v) {
  need(lhs.size() && identifier(lhs[0]), "Invalid assignment target");
  std::string name = lhs[0].s;
  if (lhs.size() == 1) {
    vars[name] = v;
    return;
  }
  need(vars.count(name), "Indexed assignment needs existing array");
  need(lhs[1].s == "(" && lhs.back().s == ")", "Invalid indexed assignment");
  Value& target = vars.at(name);
  std::vector<std::vector<Token>> parts(1);
  int nesting = 0;
  for (size_t i = 2; i + 1 < lhs.size(); ++i) {
    auto tok = lhs[i];
    if (!tok.string && (tok.s == "(" || tok.s == "["))
      ++nesting;
    if (!tok.string && (tok.s == ")" || tok.s == "]"))
      --nesting;
    if (!tok.string && tok.s == "," && nesting == 0)
      parts.emplace_back();
    else
      parts.back().push_back(tok);
  }
  need(parts.size() <= 2, "Too many indices");
  std::vector<Value> idx;
  for (size_t dim = 0; dim < parts.size(); ++dim) {
    int limit = parts.size() == 1 ? target.size() : dim == 0 ? target.rows : target.cols;
    auto tokens = parts[dim];
    Value index;
    if (tokens.size() == 1 && !tokens[0].string && tokens[0].s == ":") {
      index = Value(1, limit);
      for (int i = 0; i < limit; ++i) index.d[i] = float(i + 1);
    } else
      index = evaluate(tokens, limit);
    index = numericIndex(index, limit);
    for (auto x : index.d)
      need(x.imag() == 0 && x.real() >= 1 && x.real() <= limit && std::floor(x.real()) == x.real(),
           "Assignment index out of bounds");
    idx.push_back(index);
  }
  size_t count = idx[0].size() * (idx.size() == 2 ? idx[1].size() : 1);
  need(v.scalar() || v.size() == count, "Assignment dimensions disagree");
  if (target.logical)
    for (auto z : v.d)
      need(!std::isnan(z.real()) && !std::isnan(z.imag()),
           "NaN cannot be assigned to logical array");
  if (target.text)
    for (auto z : v.d) character(z);  // Validate before mutating character arrays.
  if (idx.size() == 1) {
    for (size_t i = 0; i < count; ++i) {
      int k = int(idx[0].d[i].real()) - 1;
      C value = v.scalar() ? v.d[0] : v.linear(i);
      target.at(k % target.rows, k / target.rows) = target.logical ? C(value != C{}) : value;
    }
  } else {
    for (size_t c = 0; c < idx[1].size(); ++c)
      for (size_t r = 0; r < idx[0].size(); ++r) {
        C value = v.scalar() ? v.d[0] : v.linear(c * idx[0].size() + r);
        target.at(int(idx[0].d[r].real()) - 1, int(idx[1].d[c].real()) - 1) =
            target.logical ? C(value != C{}) : value;
      }
  }
}
void Engine::checkWorkspace() const {
  size_t cells = 0;
  std::vector<const Closure*> closures;
  auto account = [&](const Value& value) {
    cells += value.size();
    need(cells <= 8192, "Workspace memory limit");
    if (value.closure &&
        std::find(closures.begin(), closures.end(), value.closure.get()) == closures.end()) {
      need(closures.size() < 96, "Function capture limit");
      closures.push_back(value.closure.get());
    }
  };
  need(vars.size() <= 96, "Workspace memory limit");
  for (const auto& item : vars) account(item.second);
  for (size_t index = 0; index < closures.size(); ++index) {
    if (guard)
      guard();
    for (const auto& item : closures[index]->captures) account(item.second);
  }
}
Engine::Flow Engine::execute(const std::vector<Stmt>& s, size_t first, size_t last) {
  if (guard)
    guard();
  need(++depth <= 8, "Block nesting limit");
  struct Guard {
    int& n;
    ~Guard() {
      --n;
    }
  } guard{depth};
  for (size_t pc = first; pc < last; ++pc) {
    checkpoint();
    const auto& t = s[pc].t;
    const std::string cmd = t[0].string ? "" : t[0].s;
    try {
      if (cmd == "for" || cmd == "while" || cmd == "if") {
        size_t finish = pc + 1;
        int level = 1;
        std::vector<size_t> branches{pc};
        bool sawElse = false;
        for (; finish < last; ++finish) {
          if (s[finish].t[0].string)
            continue;
          auto w = s[finish].t[0].s;
          if (w == "if" || w == "for" || w == "while")
            ++level;
          if (w == "end" && !--level) {
            need(s[finish].t.size() == 1, "Unexpected tokens after end");
            break;
          }
          if (level == 1 && (w == "else" || w == "elseif")) {
            need(cmd == "if" && !sawElse, "Invalid conditional branch order");
            need(w != "else" || s[finish].t.size() == 1, "Unexpected tokens after else");
            need(w != "elseif" || s[finish].t.size() > 1, "elseif requires a condition");
            sawElse = w == "else";
            branches.push_back(finish);
          }
        }
        need(finish < last, "Missing end for " + cmd);
        if (cmd == "for") {
          need(t.size() > 3 && t[2].s == "=" && identifier(t[1]), "for syntax: for k = values");
          Value list = evaluate(std::vector<Token>(t.begin() + 3, t.end()));
          need(!list.transfer && !list.symbolic && list.functionBody.empty(),
               "for requires a numeric or character array");
          for (int c = 0; c < list.cols; ++c) {
            Value column(list.rows, 1);
            column.text = list.text;
            column.logical = list.logical;
            for (int r = 0; r < list.rows; ++r) column.d[r] = list.at(r, c);
            vars[t[1].s] = column;
            checkWorkspace();
            Flow f = execute(s, pc + 1, finish);
            if (f == Return)
              return f;
            if (f == Break)
              break;
          }
        } else if (cmd == "while") {
          std::vector<Token> cond(t.begin() + 1, t.end());
          while (evaluate(cond).truth()) {
            checkpoint();
            Flow f = execute(s, pc + 1, finish);
            if (f == Return)
              return f;
            if (f == Break)
              break;
          }
        } else {
          branches.push_back(finish);
          for (size_t b = 0; b + 1 < branches.size(); ++b) {
            const auto& bt = s[branches[b]].t;
            bool yes =
                bt[0].s == "else" || evaluate(std::vector<Token>(bt.begin() + 1, bt.end())).truth();
            if (yes) {
              Flow f = execute(s, branches[b] + 1, branches[b + 1]);
              if (f != Normal)
                return f;
              break;
            }
          }
        }
        pc = finish;
        continue;
      }
      if (cmd == "end" || cmd == "else" || cmd == "elseif")
        throw Error("Unexpected " + cmd);
      if (cmd == "break")
        return Break;
      if (cmd == "continue")
        return Continue;
      if (cmd == "return")
        return Return;
      if (cmd == "syms") {
        need(t.size() > 1, "syms requires names");
        for (size_t k = 1; k < t.size(); ++k) {
          need(identifier(t[k]), "Invalid symbol name");
          vars[t[k].s] = symbolicValue(sym::variable(t[k].s));
          checkWorkspace();
        }
        continue;
      }
      if (cmd == "clear") {
        if (t.size() == 1)
          vars.clear();
        else
          for (size_t i = 1; i < t.size(); ++i) vars.erase(t[i].s);
        continue;
      }
      if (cmd == "clc")
        continue;
      if (cmd == "who" || cmd == "whos") {
        if (output)
          for (auto& kv : vars)
            output(kv.first + "  " + std::to_string(kv.second.rows) + "x" +
                   std::to_string(kv.second.cols) + "\n");
        continue;
      }
      if ((cmd == "hold" || cmd == "grid") && t.size() == 2 && identifier(t[1])) {
        call(cmd, {Value::str(t[1].s)});
        continue;
      }
      if ((cmd == "figure" || cmd == "clf") && t.size() == 1) {
        call(cmd, {});
        continue;
      }
      size_t eq = 0;
      for (; eq < t.size(); ++eq)
        if (t[eq].s == "=" && !t[eq].string)
          break;
      if (eq < t.size()) {
        need(eq > 0, "Missing assignment target");
        std::vector<std::string> names;
        bool multiple = t[0].s == "[" && !t[0].string;
        if (multiple) {
          need(eq > 2 && !t[eq - 1].string && t[eq - 1].s == "]", "Invalid output assignment list");
          for (size_t i = 1; i + 1 < eq; ++i) {
            if (!t[i].string && t[i].s == ",") {
              need(i > 1 && identifier(t[i - 1]) && i + 2 < eq && identifier(t[i + 1]),
                   "Invalid output assignment separator");
            } else {
              need(identifier(t[i]) && t[i].s.size() <= 63, "Invalid output assignment target");
              names.push_back(t[i].s);
            }
          }
          need(!names.empty(), "Empty output assignment list");
        }
        outputs.clear();
        Value v = evaluate(std::vector<Token>(t.begin() + eq + 1, t.end()));
        need(v.hasResult(), "Function does not return a value");
        if (multiple) {
          if (outputs.empty())
            outputs.push_back(v);
          need(outputs.size() >= names.size(), "Function has too few outputs");
          for (size_t i = 0; i < names.size(); ++i) vars[names[i]] = outputs[i];
        } else
          assign(std::vector<Token>(t.begin(), t.begin() + eq), v);
        if (!s[pc].quiet && output)
          output(t[0].s + " =\n" + format(v) + "\n");
      } else {
        if (t.size() == 1 && identifier(t[0]) && !vars.count(cmd) && readFile) {
          std::string source = readFile(cmd + ".m");
          if (!source.empty()) {
            SourceScope sourceScope(sourceName, cmd + ".m");
            auto child = statements(source);
            Flow flow = execute(child, 0, child.size());
            if (flow != Normal)
              return flow;
            continue;
          }
        }
        Value v = evaluate(t);
        if (cmd == "step" && !vars.count("step") && t.size() > 2 && t[1].s == "(" &&
            t.back().s == ")" && outputs.size() == 2) {
          Value times = outputs[1];
          call("plot", {times, v});
          plot.title = "Step response";
          plot.xlabel = "Time (s)";
          plot.ylabel = "Amplitude";
          plot.grid = true;
          continue;
        }
        if (v.hasResult()) {
          bool variableDisplay = t.size() == 1 && identifier(t[0]) && vars.count(cmd);
          if (!variableDisplay)
            vars["ans"] = v;
          if (!s[pc].quiet && output)
            output(format(v) + "\n");
        }
      }
      checkWorkspace();
    } catch (const Error& e) {
      throw e.located(sourceName, t[0].line, t[0].column);
    }
  }
  return Normal;
}
void Engine::run(const std::string& script, bool reset, const std::string& file) {
  sourceName = file;
  need(script.size() <= MAX_SCRIPT, "Script exceeds 16 KiB");
  steps = 0;
  depth = 0;
  if (reset) {
    vars.clear();
    plot.clear();
    plot.hold = false;
  }
  try {
    auto s = statements(script);
    Flow f = execute(s, 0, s.size());
    need(f != Break && f != Continue, "break/continue outside loop");
  } catch (const Error& error) {
    throw error.located(sourceName, 1, 1);
  } catch (const std::bad_alloc&) {
    throw Error("Not enough memory; shorten script or clear variables", sourceName);
  }
}
}  // namespace mm
