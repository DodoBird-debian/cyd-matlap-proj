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
                      "A=[1 2];A(sin([true true]));"}) {
    bool rejected = false;
    try {
      engine.run(source, true, "invalid.m");
    } catch (const mm::Error&) {
      rejected = true;
    }
    assert(rejected);
    engine.run("assert(2+2==4);", true);
  }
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
               "empty reductions, statistical normalization, large finite ranges and 100 "
               "randomized assignments\n";
}
