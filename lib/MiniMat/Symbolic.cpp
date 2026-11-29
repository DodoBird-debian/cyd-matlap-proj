#include "Symbolic.h"

#include <cstdio>

#include "MiniMat.h"
namespace mm {
namespace sym {
static size_t live = 0;
static void require(bool x, const char* s) {
  if (!x)
    throw Error(s);
}
Node::Node(std::string o, Z v, S x, S y)
    : op(std::move(o)),
      value(v),
      a(x),
      b(y),
      depth(1 + std::max(x ? x->depth : 0, y ? y->depth : 0)) {
  require(live < 2048, "Symbolic node limit");
  require(depth <= 48, "Symbolic expression depth limit");
  ++live;
}
Node::~Node() {
  --live;
}
S constant(Z z) {
  return std::make_shared<Node>("number", z);
}
S variable(const std::string& n) {
  return std::make_shared<Node>("var:" + n, Z{});
}
bool isConstant(S a) {
  return a && a->op == "number";
}
static bool num(S a, Z z) {
  return isConstant(a) && a->value == z;
}
static Z operation(const std::string& op, Z a, Z b) {
  if (op == "+")
    return a + b;
  if (op == "-")
    return a - b;
  if (op == "*")
    return a * b;
  if (op == "/")
    return a / b;
  if (op == "^") {
    if (b == Z{})
      return Z(1);
    if (a.imag() == 0 && b.imag() == 0 && (a.real() >= 0 || b.real() == std::floor(b.real())))
      return Z(std::pow(a.real(), b.real()));
    return std::pow(a, b);
  }
  if (op == "sin")
    return std::sin(a);
  if (op == "cos")
    return std::cos(a);
  if (op == "exp")
    return std::exp(a);
  if (op == "log")
    return std::log(a);
  if (op == "sqrt")
    return std::sqrt(a);
  if (op == "abs")
    return std::abs(a);
  if (op == "angle")
    return std::arg(a);
  if (op == "conj")
    return std::conj(a);
  if (op == "real")
    return a.real();
  if (op == "imag")
    return a.imag();
  throw Error("Unsupported symbolic operation: " + op);
}
S make(const std::string& op, S a, S b) {
  if (isConstant(a) && (!b || isConstant(b)))
    return constant(operation(op, a->value, b ? b->value : Z{}));
  if (op == "+") {
    if (num(a, 0))
      return b;
    if (num(b, 0))
      return a;
  }
  if (op == "-") {
    if (num(b, 0))
      return a;
    if (a == b)
      return constant(0);
  }
  if (op == "*") {
    if (num(a, 0) || num(b, 0))
      return constant(0);
    if (num(a, 1))
      return b;
    if (num(b, 1))
      return a;
  }
  if (op == "/") {
    if (num(b, 1))
      return a;
    if (a == b)
      return constant(1);
    if (num(a, 0))
      return constant(0);
  }
  if (op == "^") {
    if (num(b, 0))
      return constant(1);
    if (num(b, 1))
      return a;
    if (num(a, 1))
      return constant(1);
  }
  return std::make_shared<Node>(op, Z{}, a, b);
}
std::set<std::string> variables(S a) {
  if (a->op.compare(0, 4, "var:") == 0)
    return {a->op.substr(4)};
  std::set<std::string> v;
  if (a->a)
    v = variables(a->a);
  if (a->b) {
    auto b = variables(a->b);
    v.insert(b.begin(), b.end());
  }
  return v;
}
bool depends(S a, const std::string& v) {
  if (a->op == "var:" + v)
    return true;
  return (a->a && depends(a->a, v)) || (a->b && depends(a->b, v));
}
Z evaluate(S a, const std::map<std::string, Z>& values) {
  if (isConstant(a))
    return a->value;
  if (a->op.compare(0, 4, "var:") == 0) {
    auto it = values.find(a->op.substr(4));
    require(it != values.end(), "Unbound symbolic variable");
    return it->second;
  }
  return operation(a->op, evaluate(a->a, values), a->b ? evaluate(a->b, values) : Z{});
}
std::string print(S a) {
  if (isConstant(a)) {
    char b[80];
    if (std::abs(a->value.imag()) < 1e-12)
      snprintf(b, sizeof b, "%.8g", a->value.real());
    else
      snprintf(b, sizeof b, "(%.8g%+.8gi)", a->value.real(), a->value.imag());
    return b;
  }
  if (a->op.compare(0, 4, "var:") == 0)
    return a->op.substr(4);
  std::string s =
      a->b ? "(" + print(a->a) + a->op + print(a->b) + ")" : a->op + "(" + print(a->a) + ")";
  require(s.size() < 8192, "Symbolic print limit");
  return s;
}
S substitute(S a, const std::string& var, S value) {
  if (a->op == "var:" + var)
    return value;
  if (!a->a)
    return a;
  return make(a->op, substitute(a->a, var, value), a->b ? substitute(a->b, var, value) : S{});
}
S derivative(S a, const std::string& v) {
  if (!depends(a, v))
    return constant(0);
  if (a->op == "var:" + v)
    return constant(1);
  auto x = a->a, y = a->b, dx = derivative(x, v);
  auto dy = y ? derivative(y, v) : S{};
  if (a->op == "+" || a->op == "-")
    return make(a->op, dx, dy);
  if (a->op == "*")
    return make("+", make("*", dx, y), make("*", x, dy));
  if (a->op == "/")
    return make("/", make("-", make("*", dx, y), make("*", x, dy)), make("^", y, constant(2)));
  if (a->op == "^") {
    if (!depends(y, v))
      return make("*", make("*", y, make("^", x, make("-", y, constant(1)))), dx);
    return make("*", a, make("+", make("*", dy, make("log", x)), make("/", make("*", y, dx), x)));
  }
  if (a->op == "sin")
    return make("*", make("cos", x), dx);
  if (a->op == "cos")
    return make("*", constant(-1), make("*", make("sin", x), dx));
  if (a->op == "exp")
    return make("*", a, dx);
  if (a->op == "log")
    return make("/", dx, x);
  if (a->op == "sqrt")
    return make("/", dx, make("*", constant(2), a));
  throw Error("Derivative unsupported for " + a->op);
}
using Mono = std::map<std::string, int>;
using Poly = std::map<Mono, Z>;
static void compact(Poly& p) {
  for (auto i = p.begin(); i != p.end();)
    if (std::abs(i->second) < 1e-12)
      i = p.erase(i);
    else
      ++i;
  require(p.size() <= 128, "Polynomial term limit");
}
static Poly multiply(const Poly& a, const Poly& b) {
  Poly p;
  for (auto& x : a)
    for (auto& y : b) {
      Mono m = x.first;
      for (auto& k : y.first) {
        m[k.first] += k.second;
        require(m[k.first] <= 16, "Polynomial degree limit");
      }
      p[m] += x.second * y.second;
      require(p.size() <= 128, "Polynomial term limit");
    }
  compact(p);
  return p;
}
static Poly toPoly(S s) {
  require(bool(s), "Not a polynomial");
  if (isConstant(s))
    return {{Mono{}, s->value}};
  if (s->op.compare(0, 4, "var:") == 0)
    return {{Mono{{s->op.substr(4), 1}}, 1}};
  require(s->op == "+" || s->op == "-" || s->op == "*" || s->op == "/" || s->op == "^",
          "Not a polynomial");
  auto a = toPoly(s->a);
  if (s->op == "^") {
    require(isConstant(s->b) && s->b->value.imag() == 0, "Non-polynomial power");
    double f = s->b->value.real();
    require(f >= 0 && f <= 16 && f == std::floor(f), "Non-polynomial exponent");
    Poly p{{Mono{}, 1}};
    for (int k = 0; k < int(f); ++k) p = multiply(p, a);
    return p;
  }
  auto b = toPoly(s->b);
  if (s->op == "+" || s->op == "-") {
    for (auto& x : b) a[x.first] += (s->op == "+" ? 1. : -1.) * x.second;
    compact(a);
    return a;
  }
  if (s->op == "*")
    return multiply(a, b);
  if (s->op == "/") {
    require(b.size() == 1 && b.begin()->first.empty() && b.begin()->second != Z{},
            "Non-polynomial quotient");
    for (auto& x : a) x.second /= b.begin()->second;
    return a;
  }
  throw Error("Expression is not polynomial");
}
static S fromPoly(const Poly& p) {
  S sum = constant(0);
  for (auto& term : p) {
    S product = constant(term.second);
    for (auto& v : term.first)
      product = make("*", product, make("^", variable(v.first), constant(v.second)));
    sum = make("+", sum, product);
  }
  return sum;
}
std::vector<Z> polynomial(S a, const std::string& v) {
  auto p = toPoly(a);
  int degree = 0;
  for (auto& t : p)
    for (auto& x : t.first) {
      require(x.first == v, "Polynomial has other variables");
      degree = std::max(degree, x.second);
    }
  std::vector<Z> c(degree + 1);
  for (auto& t : p) {
    int d = t.first.empty() ? 0 : t.first.begin()->second;
    c[degree - d] += t.second;
  }
  return c;
}
S expand(S a) {
  return fromPoly(toPoly(a));
}
S simplify(S a) {
  try {
    return expand(a);
  } catch (const Error&) {
  }
  if (a->op == "/") {
    auto vars = variables(a);
    if (vars.size() == 1) {
      auto v = *vars.begin();
      try {
        auto x = polynomial(a->a, v), y = polynomial(a->b, v);
        if (x.size() >= y.size()) {
          std::vector<Z> q(x.size() - y.size() + 1);
          for (size_t i = 0; i < q.size(); ++i) {
            q[i] = x[i] / y[0];
            for (size_t j = 0; j < y.size(); ++j) x[i + j] -= q[i] * y[j];
          }
          double rem = 0;
          for (auto z : x) rem += std::abs(z);
          if (rem < 1e-8) {
            S s = constant(0);
            for (auto z : q) s = make("+", make("*", s, variable(v)), constant(z));
            return expand(s);
          }
        }
      } catch (const Error&) {
      }
    }
  }
  if (!a->a)
    return a;
  return make(a->op, simplify(a->a), a->b ? simplify(a->b) : S{});
}
S integrate(S a, const std::string& v) {
  S x = variable(v);
  if (!depends(a, v))
    return make("*", a, x);
  try {
    auto p = toPoly(a);
    for (auto& term : p) {
      auto it = term.first.find(v);
      int degree = (it == term.first.end() ? 0 : it->second) + 1;
      require(degree <= 16, "Integral degree limit");
    }
    Poly out;
    for (auto& term : p) {
      Mono m = term.first;
      int degree = ++m[v];
      out[m] = term.second / double(degree);
    }
    return fromPoly(out);
  } catch (const Error&) {
  }
  if (a->op == "+" || a->op == "-")
    return make(a->op, integrate(a->a, v), integrate(a->b, v));
  if (a->op == "*") {
    if (!depends(a->a, v))
      return make("*", a->a, integrate(a->b, v));
    if (!depends(a->b, v))
      return make("*", integrate(a->a, v), a->b);
  }
  if (a->op == "/" && !depends(a->b, v))
    return make("/", integrate(a->a, v), a->b);
  if (a->op == "/" && !depends(a->a, v) && a->b->op == "var:" + v)
    return make("*", a->a, make("log", x));
  if (a->op == "^" && a->a->op == "var:" + v && isConstant(a->b)) {
    Z power = a->b->value;
    if (power == Z(-1))
      return make("log", x);
    return make("/", make("^", x, constant(power + Z(1))), constant(power + Z(1)));
  }
  if (a->op == "sin" || a->op == "cos" || a->op == "exp") {
    S slope = simplify(derivative(a->a, v));
    if (!depends(slope, v)) {
      S z = a->op == "sin"   ? make("*", constant(-1), make("cos", a->a))
            : a->op == "cos" ? make("sin", a->a)
                             : a;
      return make("/", z, slope);
    }
  }
  throw Error("Integral outside supported elementary subset");
}
Z limit(S a, const std::string& v, double at, const std::string& side) {
  if (std::isinf(at)) {
    try {
      if (a->op == "/") {
        auto n = polynomial(a->a, v), d = polynomial(a->b, v);
        if (n.size() == d.size())
          return n.front() / d.front();
        if (n.size() < d.size())
          return 0;
      }
    } catch (const Error&) {
    }
    double x = at > 0 ? 1e8 : -1e8;
    Z result = evaluate(a, {{v, x}});
    require(std::isfinite(result.real()), "Limit not finite");
    return result;
  }
  if (side.empty()) {
    Z val = evaluate(a, {{v, at}});
    if (std::isfinite(val.real()) && std::isfinite(val.imag()))
      return val;
    if (a->op == "/") {
      S n = a->a, d = a->b;
      for (int k = 0; k < 8; ++k) {
        Z nv = evaluate(n, {{v, at}}), dv = evaluate(d, {{v, at}});
        if (std::abs(dv) > 1e-12)
          return nv / dv;
        require(std::abs(nv) < 1e-8, "Divergent limit");
        n = simplify(derivative(n, v));
        d = simplify(derivative(d, v));
      }
    }
  }
  auto sample = [&](double sign) {
    Z p = evaluate(a, {{v, at + sign * 1e-4}}), q = evaluate(a, {{v, at + sign * 1e-6}});
    require(std::abs(p - q) < 1e-3 * (1 + std::abs(q)), "Limit did not converge");
    return q;
  };
  if (side == "left")
    return sample(-1);
  if (side == "right")
    return sample(1);
  Z l = sample(-1), r = sample(1);
  require(std::abs(l - r) < 1e-3, "Two-sided limit does not exist");
  return (l + r) / 2.;
}
}  // namespace sym
}  // namespace mm
