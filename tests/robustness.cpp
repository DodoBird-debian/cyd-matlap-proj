#include <cassert>
#include <iostream>
#include <random>

#include "MiniMat.h"
using namespace mm;
int main() {
  Engine e;
  auto reject = [&](std::string s) {
    bool failed = false;
    try {
      e.run(s, true);
    } catch (const std::exception&) {
      failed = true;
    }
    assert(failed);
    e.run("assert(2+2==4);", true);
  };
  for (auto s : {"A=zeros(100,100);",
                 "x=1:0:4;",
                 "x=1:100000;",
                 "a=[1 2]; b=a(0);",
                 "a=[1 2]; a(3)=9;",
                 "a=[1 2;3];",
                 "a='unterminated;",
                 "for k=1:5; a=k;",
                 "end",
                 "if 1; a=1; end; end",
                 "A=[1 2;2 4]; x=A\\[1;2];",
                 "while 1; end;",
                 "break",
                 "continue",
                 "mystery(3);",
                 "x=1/0;",
                 "s=tf([1 2 3],[1 2]);",
                 "step(tf(1,[1 1]),[0 1 0]);",
                 "step(tf(1,[1 1]),[0 1e30]);",
                 "fprintf('%999999f',1);",
                 "fprintf('%d',Inf);",
                 "fprintf('%d',1e30);",
                 "char(NaN);",
                 "char(1e30);",
                 "char(-1);",
                 "axis([0 Inf 0 1]);",
                 "axis([0 1 0 NaN]);",
                 "axis([0 1j 0 1]);",
                 "upper(Inf);",
                 "lower(NaN);",
                 "bin2dec([Inf]);",
                 "hex2dec([1e30]);",
                 "syms x; int(abs(x),x);",
                 "syms x; limit(abs(x)/x,x,0);"})
    reject(s);
  std::string deeply = "1";
  for (int i = 0; i < 40; ++i) deeply = "(" + deeply + ")";
  reject("a=" + deeply + ";");
  std::mt19937 rng(42);
  std::uniform_real_distribution<float> dist(-5, 5);
  for (int trial = 0; trial < 100; ++trial) {
    Value a(3, 3), b(3, 2);
    for (auto& z : a.d) z = C(dist(rng), dist(rng));
    for (int i = 0; i < 3; ++i) a.at(i, i) += C(15);
    for (auto& z : b.d) z = C(dist(rng), dist(rng));
    Value x = binary("\\", a, b), res = binary("-", binary("*", a, x), b);
    for (auto z : res.d) assert(std::abs(z) < 0.00002);
  }
  e.readFile = [](const std::string& n) {
    if (n == "fun.m")
      return std::string("function [a,b]=fun(x)\na=0;\nfor k=1:x\na=a+k;\nend\nb=2*a;\n");
    if (n == "child.m")
      return std::string("parent=parent+1;");
    return std::string{};
  };
  e.run(
      "parent=9; child; assert(parent==10); [a,b]=fun(4); assert(a==10); assert(b==20); "
      "assert(parent==10);",
      true);
  e.run(
      "figure; subplot(2,2,1); plot(1:4); legend('one'); subplot(2,2,2); stem(1:4); "
      "subplot(2,2,3:4); plot([1 4 2]); subplot(2,2,1); hold on; plot([2 2 2 2]);",
      true);
  assert(e.plot.panels.size() == 2);
  assert(e.plot.curves.size() == 2);
  assert(e.plot.legend[0] == "one");
  assert(e.plot.points() == 15);
  // Random byte/token input must either finish or produce an ordinary diagnostic.
  const std::string alphabet = "ab0123+-*/^:;=[]()'%,.~ &|\n\xFF\x80";
  for (int trial = 0; trial < 3000; ++trial) {
    std::string s;
    int count = rng() % 70;
    for (int k = 0; k < count; ++k) s += alphabet[rng() % alphabet.size()];
    try {
      e.run(s, true);
    } catch (const std::exception&) {
    }
  }
  e.run("figure;plot([1 2]);axis([0 3 0 3]);", true);
  try {
    e.run("axis([3 0 0 3]);");
    assert(false);
  } catch (const Error&) {
  }
  assert(e.plot.manual && e.plot.xmin == 0 && e.plot.xmax == 3);
  e.run("r=sort([2 NaN 1]);assert(r(1)==1);assert(r(2)==2);assert(r(3)~=r(3));", true);
  e.run("figure;step(tf(1,[1 1]),0:0.1:2);", true);
  assert(e.plot.curves.size() == 1 &&
         std::abs(e.plot.curves[0].y.back() - (1 - std::exp(-2))) < 0.0001);
  std::cout << "ROBUSTNESS PASSED: bounds, control flow, complex solves, functions, plots, 3000 "
               "malformed inputs\n";
}
