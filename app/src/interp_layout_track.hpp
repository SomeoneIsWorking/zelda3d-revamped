// The layout track of frame interpolation (docs/plans/replay-interpolation.md): the UI layouts
// the draw queues are worked out before it (MM3D's UiLayout_Calc runs in the screens' step), so
// each queued layout's widgets have their screen transform and alpha blended between two ticks.
// A widget pairs by its layout's and its own address while its layout is queued in both; a layout
// one of whose widgets jumped (a cursor moved to another cell) is drawn as it is.
#pragma once

#include "core/section_replay.h"
#include "motion_blend.hpp"
#include "section_memory.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace z3d::app {

// Guest addresses and offsets from the manifest's "interpolation" table.
struct LayoutAddresses {
  std::vector<uint32_t> drawCalls; // the branches that queue a layout's draw
  uint32_t drawArg;                // which of their arguments is the layout
  uint32_t root;                   // offsets in a layout
  uint32_t children;               // offsets in a widget
  uint32_t childCount;
  uint32_t layout; // the layout a widget stands for, or 0
  uint32_t world;
  uint32_t worldAlpha;
};

class LayoutTrack {
public:
  explicit LayoutTrack(LayoutAddresses addresses)
      : addresses_(std::move(addresses)),
        calls_(addresses_.drawCalls.begin(), addresses_.drawCalls.end()) {
  }

  [[nodiscard]] const std::vector<uint32_t> &drawCalls() const {
    return addresses_.drawCalls;
  }

  // Takes the widgets of the layouts the real section queued, as they stood at its start.
  void sample(Core::SectionReplay &replay) {
    previous_ = std::move(current_);
    current_.clear();
    for (const Core::SectionReplay::Call &call : replay.SectionCensus().calls) {
      if (!calls_.contains(call.site)) {
        continue;
      }
      const uint32_t layout = call.args.at(addresses_.drawArg);
      if (layout == 0 || current_.contains(layout)) {
        continue;
      }
      // A layout made during the section stood in freed memory at its start: it has no place there
      // to blend from, and is drawn as it is.
      if (Widgets widgets; walk(replay, layout + addresses_.root, widgets, 0)) {
        current_.emplace(layout, std::move(widgets));
      }
    }
  }

  struct Counts {
    uint64_t paired = 0;
    uint64_t unpaired = 0;
  };
  // The paired layouts' widgets a fraction `t` of the way from the previous tick.
  Counts inputs(float t, std::vector<Core::SectionReplay::Input> &out) const {
    Counts counts;
    for (const auto &[layout, to] : current_) {
      const auto from = previous_.find(layout);
      if (from == previous_.end() || jumped(from->second, to)) {
        ++counts.unpaired;
        continue;
      }
      ++counts.paired;
      for (const auto &[widget, now] : to) {
        const auto before = from->second.find(widget);
        if (before == from->second.end()) {
          continue;
        }
        const Widget &was = before->second;
        if (!finite(was) || !finite(now)) {
          continue;
        }
        if (was.world != now.world) {
          Mtx34 world{};
          for (std::size_t i = 0; i < world.size(); ++i) {
            world[i] = lerp(was.world[i], now.world[i], t);
          }
          out.push_back(replayInput(widget + addresses_.world, world));
        }
        if (was.alpha != now.alpha) {
          out.push_back(replayInput(widget + addresses_.worldAlpha, lerp(was.alpha, now.alpha, t)));
        }
      }
    }
    return counts;
  }

private:
  struct Widget {
    Mtx34 world{};
    float alpha = 0;
  };
  using Widgets = std::unordered_map<uint32_t, Widget>;

  // A layout's widgets and its sub-layouts' come to a few hundred; past these the tree is not one.
  static constexpr int kDepth = 16;
  static constexpr uint32_t kChildren = 256;
  static constexpr std::size_t kWidgets = 4096;
  // A widget whose screen place moved further than this in one tick jumped (pixels).
  static constexpr float kJump = 24.0F;
  // The translation's places in a widget's world transform.
  static constexpr std::size_t kTranslateX = 3;
  static constexpr std::size_t kTranslateY = 7;

  // Whether what stands at `widget` is a tree of widgets.
  bool walk(Core::SectionReplay &replay, uint32_t widget, Widgets &widgets, int depth) const {
    if (widgets.contains(widget)) {
      return true;
    }
    if (depth > kDepth || widgets.size() >= kWidgets ||
        !replay.Mapped(widget + addresses_.world, sizeof(Mtx34)) ||
        !replay.Mapped(widget + addresses_.children, sizeof(uint32_t)) ||
        !replay.Mapped(widget + addresses_.layout, sizeof(uint32_t))) {
      return false;
    }
    widgets[widget] = Widget{
        .world = readStart<Mtx34>(replay, widget + addresses_.world),
        .alpha = readStart<float>(replay, widget + addresses_.worldAlpha),
    };
    const auto children = readStart<uint32_t>(replay, widget + addresses_.children);
    const uint32_t count =
        children != 0 ? readStart<uint32_t>(replay, widget + addresses_.childCount) : 0;
    if (count > kChildren || (count != 0 && !replay.Mapped(children, count * 4))) {
      return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
      if (const auto child = readStart<uint32_t>(replay, children + i * 4);
          child != 0 && !walk(replay, child, widgets, depth + 1)) {
        return false;
      }
    }
    const auto sub = readStart<uint32_t>(replay, widget + addresses_.layout);
    return sub == 0 || walk(replay, sub + addresses_.root, widgets, depth + 1);
  }

  // A widget the layout never worked out holds what its memory held.
  static bool finite(const Widget &widget) {
    return std::isfinite(widget.alpha) &&
           std::all_of(widget.world.begin(), widget.world.end(), [](float value) {
             return std::isfinite(value);
           });
  }

  static bool jumped(const Widgets &from, const Widgets &to) {
    for (const auto &[widget, now] : to) {
      const auto before = from.find(widget);
      if (before == from.end() || !finite(before->second) || !finite(now)) {
        continue;
      }
      const float dx = now.world[kTranslateX] - before->second.world[kTranslateX];
      const float dy = now.world[kTranslateY] - before->second.world[kTranslateY];
      if (std::hypot(dx, dy) > kJump) {
        return true;
      }
    }
    return false;
  }

  LayoutAddresses addresses_;
  std::unordered_set<uint32_t> calls_;
  std::unordered_map<uint32_t, Widgets> previous_;
  std::unordered_map<uint32_t, Widgets> current_;
};

} // namespace z3d::app
