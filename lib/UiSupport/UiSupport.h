#pragma once
#include <algorithm>
#include <string>
#include <vector>
namespace ui {
struct Snapshot {
  std::string text;
  size_t cursor;
};
struct Editor {
  std::vector<Snapshot> undo, redo;
  std::string clipboard;
  int anchor = -1;
  bool keyboard = true, indent = true;
  void reset() {
    undo.clear();
    redo.clear();
    anchor = -1;
  }
  static void trim(std::vector<Snapshot>& stack) {
    size_t bytes = 0;
    for (const auto& s : stack) bytes += s.text.size();
    while (stack.size() > 20 || (bytes > 32768 && stack.size() > 1)) {
      bytes -= stack.front().text.size();
      stack.erase(stack.begin());
    }
  }
  void record(const std::string& text, size_t cursor) {
    undo.push_back({text, cursor});
    trim(undo);
    redo.clear();
  }
  bool restore(std::string& text, size_t& cursor, bool forward) {
    auto& from = forward ? redo : undo;
    auto& to = forward ? undo : redo;
    if (from.empty())
      return false;
    to.push_back({text, cursor});
    trim(to);
    text = std::move(from.back().text);
    cursor = from.back().cursor;
    from.pop_back();
    anchor = -1;
    return true;
  }
  std::pair<size_t, size_t> selection(size_t cursor) const {
    size_t start = anchor < 0 ? cursor : size_t(anchor);
    return {std::min(start, cursor), std::max(start, cursor)};
  }
  std::string newline(const std::string& text, size_t cursor) const {
    if (!indent)
      return "\n";
    size_t previous = cursor ? text.rfind('\n', cursor - 1) : std::string::npos;
    size_t start = previous == std::string::npos ? 0 : previous + 1, end = start;
    while (end < cursor && text[end] == ' ') ++end;
    std::string prefix = text.substr(start, end - start), line = text.substr(end, cursor - end);
    for (auto word : {"for ", "while ", "if ", "elseif ", "else", "function "})
      if (line.compare(0, std::string(word).size(), word) == 0) {
        prefix += "  ";
        break;
      }
    return "\n" + prefix;
  }
};
struct History {
  std::vector<std::string> items;
  std::string draft;
  int position = 0;
  void add(const std::string& text) {
    if (!text.empty() && (items.empty() || items.back() != text))
      items.push_back(text);
    if (items.size() > 16)
      items.erase(items.begin());
    position = items.size();
    draft.clear();
  }
  std::string move(int direction, const std::string& current) {
    if (position == int(items.size()))
      draft = current;
    position = std::clamp(position + direction, 0, int(items.size()));
    return position == int(items.size()) ? draft : items[position];
  }
};
struct Bounds {
  double xmin = 0, xmax = 1, ymin = 0, ymax = 1;
};
struct PlotTools {
  bool enabled = false, manual = false;
  int panel = 0, cursor = 0;
  bool selected[2] = {false, false};
  double x[2] = {0, 0}, y[2] = {0, 0};
  Bounds bounds;
  void reset() {
    manual = false;
    selected[0] = selected[1] = false;
    cursor = 0;
  }
  void zoom(double factor) {
    double cx = (bounds.xmin + bounds.xmax) / 2, cy = (bounds.ymin + bounds.ymax) / 2;
    double dx = (bounds.xmax - bounds.xmin) * factor / 2,
           dy = (bounds.ymax - bounds.ymin) * factor / 2;
    if (dx < 1e-30 || dy < 1e-30 || dx > 1e40 || dy > 1e40)
      return;
    bounds = {cx - dx, cx + dx, cy - dy, cy + dy};
    manual = true;
  }
  void pan(int dx, int dy) {
    double xshift = (bounds.xmax - bounds.xmin) * dx * .2,
           yshift = (bounds.ymax - bounds.ymin) * dy * .2;
    bounds.xmin += xshift;
    bounds.xmax += xshift;
    bounds.ymin += yshift;
    bounds.ymax += yshift;
    manual = true;
  }
};
}  // namespace ui
