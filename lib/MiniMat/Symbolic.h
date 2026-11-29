#pragma once
#include <complex>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
namespace mm {
namespace sym {
using Z = std::complex<double>;
struct Node;
using S = std::shared_ptr<const Node>;
struct Node {
  std::string op;
  Z value;
  S a, b;
  size_t depth;
  Node(std::string o, Z v, S x = {}, S y = {});
  ~Node();
};
S constant(Z z);
S variable(const std::string& n);
S make(const std::string& op, S a, S b = {});
bool isConstant(S a);
bool depends(S a, const std::string& v);
std::set<std::string> variables(S a);
Z evaluate(S a, const std::map<std::string, Z>& values = {});
std::string print(S a);
S substitute(S a, const std::string& var, S value);
S derivative(S a, const std::string& var);
S integrate(S a, const std::string& var);
S expand(S a);
S simplify(S a);
std::vector<Z> polynomial(S a, const std::string& var);
Z limit(S a, const std::string& var, double at, const std::string& side);
}  // namespace sym
}  // namespace mm
