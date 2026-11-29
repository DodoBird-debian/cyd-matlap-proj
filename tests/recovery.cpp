#include <cassert>
#include <iostream>
#include <new>

#include "MiniMat.h"

int main() {
  mm::Engine engine;
  engine.run("kept=42;", true, "caller.m");
  engine.readFile = [](const std::string& name) {
    return name == "fault.m" ? std::string("function y=fault(x)\ny=x+1;\n") : std::string{};
  };
  // Model a heap allocation failure after switching to the private workspace,
  // before the first parameter can be installed.
  engine.guard = [&] {
    if (engine.vars.empty())
      throw std::bad_alloc();
  };
  bool failed = false;
  try {
    engine.call("fault", {mm::Value(mm::C(1))});
  } catch (const std::bad_alloc&) {
    failed = true;
  }
  assert(failed && engine.vars.size() == 1 && engine.vars.at("kept").real() == 42);
  assert(engine.sourceName == "caller.m");
  engine.guard = {};
  for (int i = 0; i < 8; ++i) assert(engine.call("fault", {mm::Value(mm::C(1))}).real() == 2);
  assert(engine.vars.size() == 1 && engine.vars.at("kept").real() == 42);

  engine.run("fn=@(kept,b)kept+b;", false, "anonymous.m");
  // Fail during the second binding, after the first argument has shadowed an
  // existing caller variable. Both that variable and the handle must survive.
  engine.guard = [&] {
    auto kept = engine.vars.find("kept");
    if (kept != engine.vars.end() && kept->second.real() == 1)
      throw std::bad_alloc();
  };
  failed = false;
  try {
    engine.call("fn", {mm::Value(mm::C(1)), mm::Value(mm::C(2))});
  } catch (const std::bad_alloc&) {
    failed = true;
  }
  assert(failed && engine.vars.size() == 2 && engine.vars.at("kept").real() == 42);
  assert(!engine.vars.count("b") && !engine.vars.at("fn").functionBody.empty());
  engine.guard = {};
  for (int i = 0; i < 8; ++i)
    assert(engine.call("fn", {mm::Value(mm::C(1)), mm::Value(mm::C(2))}).real() == 3);
  assert(engine.vars.at("kept").real() == 42 && !engine.vars.count("b"));

  std::string parameters;
  std::vector<mm::Value> arguments;
  for (int i = 0; i < 100; ++i) {
    if (i)
      parameters += ',';
    parameters += "p" + std::to_string(i);
    arguments.emplace_back(mm::C(1));
  }
  engine.readFile = [&](const std::string& name) {
    return name == "wide.m" ? "function y=wide(" + parameters + ")\ny=1;\n" : std::string{};
  };
  failed = false;
  try {
    engine.call("wide", arguments);
  } catch (const mm::Error& error) {
    assert(error.message == "Workspace memory limit" && error.file == "wide.m" && error.line == 1);
    failed = true;
  }
  assert(failed && engine.vars.size() == 2 && engine.vars.at("kept").real() == 42);
  assert(engine.call("fn", {mm::Value(mm::C(2)), mm::Value(mm::C(3))}).real() == 5);
  std::cout << "RECOVERY TESTS PASSED: caller variables, function handles and call depth survive "
               "binding failures; parameter workspaces remain bounded\n";
}
