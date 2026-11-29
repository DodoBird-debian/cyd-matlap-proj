#include <cassert>
#include <iostream>
#include <random>

#include "LabGuides.h"
#include "MiniMat.h"
#include "UiSupport.h"
int main() {
  ui::Editor edit;
  std::string source = "one";
  size_t cursor = 3;
  edit.record(source, cursor);
  source += " two";
  cursor = 7;
  assert(edit.restore(source, cursor, false) && source == "one" && cursor == 3);
  assert(edit.restore(source, cursor, true) && source == "one two" && cursor == 7);
  edit.anchor = 1;
  assert(edit.selection(4) == std::make_pair(size_t(1), size_t(4)));
  assert(edit.newline("  for k=1:3", 11) == "\n    ");
  edit.indent = false;
  assert(edit.newline("  for k=1:3", 11) == "\n");
  for (int i = 0; i < 100; ++i) edit.record(std::string(16000, 'x'), 0);
  assert(edit.undo.size() <= 2);
  ui::History history;
  history.add("a=1");
  history.add("a=1");
  history.add("b=2");
  assert(history.items.size() == 2);
  assert(history.move(-1, "draft") == "b=2");
  assert(history.move(-1, "") == "a=1");
  assert(history.move(1, "") == "b=2");
  assert(history.move(1, "") == "draft");
  ui::PlotTools tools;
  tools.bounds = {0, 10, -1, 1};
  tools.zoom(.5);
  assert(tools.bounds.xmin == 2.5 && tools.bounds.xmax == 7.5);
  tools.pan(1, 1);
  assert(tools.bounds.xmin == 3.5 && tools.bounds.ymin == -.3);
  mm::Engine e;
  try {
    e.run("a=1;\nA=zeros(2,3); B=zeros(2,2);\nx=A*B;", true, "bad.m");
    assert(false);
  } catch (const mm::Error& error) {
    assert(error.file == "bad.m" && error.line == 3 && error.column == 4);
    assert(error.message.find("2x3 by 2x2") != std::string::npos);
  }
  e.readFile = [](const std::string& name) {
    return name == "broken.m" ? "function y=broken(x)\ny=missing(x);\n" : "";
  };
  try {
    e.run("a=broken(1);", true, "parent.m");
    assert(false);
  } catch (const mm::Error& error) {
    assert(error.file == "broken.m" && error.line == 2);
  }
  try {
    e.run("a=1;\nx='oops", true, "quote.m");
    assert(false);
  } catch (const mm::Error& error) {
    assert(error.file == "quote.m" && error.line == 2 && error.column == 3);
  }
  e.run("assert(sum([1e8 1 -1e8])==1);assert(abs(mean(ones(1,16)*1e38)/1e38-1)<0.00001);", true);
  e.run("text='abc';", true);
  try {
    e.run("text(1)=Inf;");
    assert(false);
  } catch (const mm::Error&) {
  }
  assert(e.vars.at("text").string() == "abc");
  std::string symbols = "syms", names;
  for (int i = 0; i < 100; ++i) symbols += " s" + std::to_string(i);
  try {
    e.run(symbols, true);
    assert(false);
  } catch (const mm::Error& error) {
    assert(error.message == "Workspace memory limit");
  }
  for (int i = 0; i < 96; ++i) names += "v" + std::to_string(i) + "=1;";
  try {
    e.run(names + "for k=1:1;end;", true);
    assert(false);
  } catch (const mm::Error& error) {
    assert(error.message == "Workspace memory limit");
  }
  std::mt19937 random(77);
  for (int count : {1, 2, 4, 7, 8, 31, 64, 128, 257, 2048}) {
    mm::Value input(1, count);
    for (auto& z : input.d)
      z = mm::C(float(int(random() % 200) - 100) / 100, float(int(random() % 200) - 100) / 100);
    auto transformed = e.call("fft", {input}), restored = e.call("ifft", {transformed});
    for (int i = 0; i < count; ++i) assert(std::abs(restored.d[i] - input.d[i]) < 2e-5);
    if (count <= 257)
      for (int k = 0; k < count; ++k) {
        std::complex<double> reference{};
        for (int j = 0; j < count; ++j)
          reference += std::complex<double>(input.d[j].real(), input.d[j].imag()) *
                       std::polar(1., -6.283185307179586 * k * j / count);
        assert(std::abs(reference - std::complex<double>(transformed.d[k].real(),
                                                         transformed.d[k].imag())) < 1e-4);
      }
  }
  e.run("A=1e-20*[3 1;1 2];b=1e-20*[9;8];x=A\\b;assert(max(abs(x-[2;3]))<0.0001);", true);
  for (auto code : {"x=[1 1;1 1.0000001]\\[1;2];", "x=tf(1,[1 NaN]);", "step(tf(1,[1 1]),[0 1j]);",
                    "filter(1,[1 -1e30],[1 1 1]);"}) {
    bool rejected = false;
    try {
      e.run(code, true);
    } catch (const mm::Error&) {
      rejected = true;
    }
    assert(rejected);
  }
  for (float rate : {.01f, .1f, 1.f, 10.f, 100.f}) {
    mm::Value denominator(1, 2);
    denominator.d = {1, rate};
    auto system = e.call("tf", {mm::Value(mm::C(rate)), denominator});
    mm::Value times(1, 101);
    for (int i = 0; i < 101; ++i) times.d[i] = i * .05f / rate;
    auto response = e.call("step", {system, times});
    for (int i = 0; i < 101; ++i)
      assert(std::abs(response.d[i].real() - (1 - std::exp(-rate * times.d[i].real()))) < 2e-5);
  }
  for (const auto& guide : Guides)
    for (double value : {guide.minimum, std::stod(guide.initial), guide.maximum}) {
      e.run(std::string(guide.before) + std::to_string(value) + guide.after, true, "guide.m");
    }
  std::cout << "UPGRADE TESTS PASSED: editor history/selection, plot transforms, source locations, "
               "reference FFT, scaled solves, analytic step responses, all 10 guides at "
               "min/default/max\n";
}
