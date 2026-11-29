#include <cassert>
#include <fstream>
#include <iostream>
#include <random>

#include "MiniMat.h"
std::string read(const std::string& name) {
  std::ifstream file(name);
  return std::string(std::istreambuf_iterator<char>(file), {});
}
int main() {
  mm::Engine engine;
  engine.output = [](const std::string& line) { std::cout << line; };
  engine.run(read("tests/interpreter_edges.m"), true, "interpreter_edges.m");
  engine.run(read("tests/interpreter_round2.m"), true, "interpreter_round2.m");
  assert(engine.vars.at("letter").text && engine.vars.at("last").text);
  assert(engine.vars.at("mask").logical && engine.vars.at("column").logical);
  for (auto source : {"x=.;",
                      "x=end;",
                      "x=sum(end);",
                      "A=[1 2]; A(sum(end)+1)=4;",
                      "std([1 2 3],2);",
                      "std([1 2 3],-1);",
                      "sum([1 2],'descend');",
                      "sort([1 2],'bogus');",
                      "f=@(x,x)x;",
                      "x=disp(1);",
                      "f=@()7; f+1;",
                      "f=@()7; +f;",
                      "f=@()7; -f;",
                      "f=@()7; f\';",
                      "reshape(tf(1,[1 1]),0,0);",
                      "sin(tf(1,[1 1]));",
                      "syms x; [x 1];",
                      "A=[1 2];A([true false true]);",
                      "A=[true false];A(1)=NaN;",
                      "A=[1 2];A(sin([true true]));",
                      "x=true || +;",
                      "x=false && /2;",
                      "x=true || missing(,);",
                      "x=false && (1+);",
                      "x=true || [1+];",
                      "A=[1 2];A(':')=7;",
                      "[a,b]=size([1 2])+1;",
                      "[a,b]=size([1 2])';",
                      "[a,b]=[size([1 2])];",
                      "[a,b]=+size([1 2]);",
                      "A=[1 2];[a,b]=A(size(1));",
                      "[a+b]=size([1 2]);",
                      "[a(1),b]=size([1 2]);",
                      "[a,,b]=size([1 2]);",
                      "[]=size([1 2]);",
                      "if 1; else; elseif 1; end;",
                      "if 0; else; else; end;",
                      "for k=[]; else; end;",
                      "while 0; elseif 1; end;",
                      "if 1; else x=2; end;",
                      "if 1; end x=2;",
                      "if 1; elseif; end;",
                      "for k=tf(1,[1 1]); end;"}) {
    bool rejected = false;
    try {
      engine.run(source, true, "invalid.m");
    } catch (const mm::Error&) {
      rejected = true;
    }
    assert(rejected);
    engine.run("assert(2+2==4);", true);
  }
  // Skipped operands must still respect the parser/ESP32 stack budget.
  try {
    engine.run("x=true || " + std::string(80, '(') + "1" + std::string(80, ')') + ";", true);
    assert(false);
  } catch (const mm::Error&) {
  }
  engine.run("assert(2+2==4);", true);
  engine.run("clear;figure;x=true || plot(1:3);y=false && input('skip');", true);
  assert(!engine.plot.hasData());
  // A malformed target must be rejected before evaluating a plot-producing RHS.
  try {
    engine.run("[a+b]=plot(1:3);", true);
    assert(false);
  } catch (const mm::Error&) {
  }
  assert(!engine.plot.hasData());
  engine.readFile = [](const std::string& name) {
    return name == "factory.m" ? "function f=factory(scale)\nf=@(x)scale*x;\n" : "";
  };
  engine.run("f=factory(3);assert(f(4)==12);g=factory(7);assert(g(4)==28);assert(f(4)==12);", true);
  for (auto header : {"function y=bad(x,x)", "function y=bad(x+1)", "function [y,y]=bad(x)",
                      "'function' y=bad(x)"}) {
    engine.readFile = [&](const std::string& name) {
      return name == "bad.m" ? std::string(header) + "\ny=1;\n" : std::string{};
    };
    engine.run("kept=42;", true);
    bool rejected = false;
    try {
      engine.call("bad", {mm::Value(mm::C(1)), mm::Value(mm::C(2))});
    } catch (const mm::Error&) {
      rejected = true;
    }
    assert(rejected && engine.vars.at("kept").real() == 42);
  }
  engine.readFile = {};
  engine.run("offset=2;\nf=@(x)missing(x)+offset;", true, "definition.m");
  try {
    engine.run("f(3);", false, "caller.m");
    assert(false);
  } catch (const mm::Error& error) {
    assert(error.file == "definition.m" && error.line == 2);
  }
  engine.run("figure;x=str2double('plot(1:3)');", true);
  assert(!engine.plot.hasData());
  // Capture copies must count against the same workspace budget as arrays.
  try {
    engine.run("A=ones(1,2048);f=@()A;g=@()A;h=@()A;i=@()A;", true);
    assert(false);
  } catch (const mm::Error& error) {
    assert(error.message == "Workspace memory limit");
  }
  try {
    engine.run("f=@(x)x;for k=1:110;previous=f;f=@(x)previous(x);end;", true);
    assert(false);
  } catch (const mm::Error& error) {
    assert(error.message == "Function capture nesting limit");
  }
  // Handles sharing one immutable environment should not be counted repeatedly.
  engine.run("A=ones(1,2048);f=@()A;g=f;h=f;i=f;clear A;assert(sum(i())==2048);", true);
  // Independently evaluate left-associated power chains within float range.
  for (int base = 1; base <= 5; ++base)
    for (int first = 0; first <= 4; ++first)
      for (int second = 0; second <= 4; ++second) {
        auto result = engine.eval(std::to_string(base) + "^" + std::to_string(first) + "^" +
                                  std::to_string(second));
        double expected = std::pow(std::pow(double(base), first), second);
        assert(std::abs(double(result.real()) - expected) <=
               1e-6 * std::max(1.0, std::abs(expected)));
      }
  // Randomized numeric indexing and nested-end assignments checked independently.
  std::mt19937 random(251);
  for (int trial = 0; trial < 100; ++trial) {
    int size = 2 + random() % 30, selected = 1 + random() % size;
    engine.run(
        "A=1:" + std::to_string(size) + ";B=[1 " + std::to_string(selected) + "];A(B(end))=-7;",
        true);
    const auto& result = engine.vars.at("A");
    for (int index = 0; index < size; ++index)
      assert(result.d[index].real() == (index == selected - 1 ? -7 : index + 1));
  }
  std::cout << "INTERPRETER REVIEW PASSED: literals, nested indexing, answer values, closures, "
               "empty reductions, statistical normalization, large finite ranges, 125 power chains "
               "and 100 "
               "randomized assignments\n";
}
