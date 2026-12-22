#include "imaging/draw.hpp"

#include "imaging/arithmetic.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

// Halves away from 0, and towards it.
template <typename Real> int roundedUp(Real value) {
  return static_cast<int>(value >= 0 ? std::floor(value + Real{0.5})
                                     : -std::floor(std::abs(value) + Real{0.5}));
}
template <typename Real> int roundedDown(Real value) {
  return static_cast<int>(value >= 0 ? std::ceil(value - Real{0.5})
                                     : -std::ceil(std::abs(value) - Real{0.5}));
}

// One colour going onto an image, only where `mask` is not 0 when there is one.
struct Pen {
  Image &image;
  Colour colour{};
  const Image *mask = nullptr;

  // Both ends inside.
  void row(Place from, int right) const {
    const int y = from.y;
    if (y < 0 || y >= image.size.height) {
      return;
    }
    for (int x = std::max(from.x, 0); x <= std::min(right, image.size.width - 1); ++x) {
      if (mask == nullptr || *mask->at(x, y) != 0) {
        std::copy_n(colour.begin(), image.channels, image.at(x, y));
      }
    }
  }
  void dot(int x, int y) const {
    if (x >= 0 && y >= 0 && x < image.size.width && y < image.size.height) {
      std::copy_n(colour.begin(), image.channels, image.at(x, y));
    }
  }
};

// A pixel's place, as every shape takes its coordinates: cut to whole numbers.
Place whole(Point point) {
  return {static_cast<int>(point.x), static_cast<int>(point.y)};
}

std::vector<Place> whole(std::span<const Point> points) {
  std::vector<Place> out;
  for (const Point &point : points) {
    out.push_back(whole(point));
  }
  return out;
}

// A line a pixel wide (Bresenham), its last pixel left out.
void thinLine(const Pen &pen, Place from, Place to) {
  if (from.y == to.y) {
    if (to.x > from.x) {
      pen.row(from, to.x - 1);
    } else if (from.x > to.x) {
      pen.row({to.x + 1, from.y}, from.x);
    }
    return;
  }
  const int dx = std::abs(to.x - from.x);
  const int dy = std::abs(to.y - from.y);
  const int right = to.x < from.x ? -1 : 1;
  const int below = to.y < from.y ? -1 : 1;
  const bool flat = dx > dy;
  const int steps = std::max(dx, dy);
  const int side = std::min(dx, dy);
  int error = 2 * side - steps;
  for (int step = 0; step < steps; ++step) {
    pen.dot(from.x, from.y);
    if (error >= 0) {
      (flat ? from.y : from.x) += flat ? below : right;
      error -= 2 * steps;
    }
    error += 2 * side;
    (flat ? from.x : from.y) += flat ? right : below;
  }
}

struct Edge {
  Place from;
  int left = 0;
  int right = 0;
  int top = 0;
  int bottom = 0;
  float slope = 0;

  Edge(Place from, Place to)
      : from(from), left(std::min(from.x, to.x)), right(std::max(from.x, to.x)),
        top(std::min(from.y, to.y)), bottom(std::max(from.y, to.y)),
        slope(from.y == to.y
                  ? 0.0F
                  : static_cast<float>(to.x - from.x) / static_cast<float>(to.y - from.y)) {
  }
  [[nodiscard]] float at(int y) const {
    return static_cast<float>(y - from.y) * slope + static_cast<float>(from.x);
  }
  [[nodiscard]] bool endsAt(int y) const {
    return y == top || y == bottom;
  }
  [[nodiscard]] bool spans(int y) const {
    return y >= top && y <= bottom;
  }
};

// Where `edge` crosses the row `y` that it ends in: a corner it shares with an edge before it goes
// at most a pixel past where the two are in the next row, so a sharp corner has no long spike.
float cornered(int y, const std::vector<const Edge *> &edges, size_t index) {
  const Edge &edge = *edges[index];
  const float x = edge.at(y);
  for (size_t before = 0; before < index; ++before) {
    const Edge &other = *edges[before];
    if (!other.endsAt(y) || other.slope == 0 || std::round(x) != std::round(other.at(y))) {
      continue;
    }
    const int next = y == edge.bottom ? y - 1 : y + 1;
    if (!other.spans(next)) {
      continue;
    }
    const float mine = edge.at(next);
    const float theirs = other.at(next);
    if (x > mine + 1 && x > theirs + 1) {
      return std::round(std::max(mine, theirs)) + 1;
    }
    if (x < mine - 1 && x < theirs - 1) {
      return std::round(std::min(mine, theirs)) - 1;
    }
    break;
  }
  return x;
}

void fillEdges(const Pen &pen, const std::vector<Edge> &edges) {
  std::vector<const Edge *> sloped;
  int top = pen.image.size.height - 1;
  int bottom = 0;
  for (const Edge &edge : edges) {
    top = std::min(top, edge.top);
    bottom = std::max(bottom, edge.bottom);
    if (edge.top == edge.bottom) {
      pen.row({edge.left, edge.top}, edge.right);
    } else {
      sloped.push_back(&edge);
    }
  }
  bottom = std::min(bottom, pen.image.size.height);
  std::vector<float> crossings;
  for (int y = std::max(top, 0); y <= bottom; ++y) {
    crossings.clear();
    for (size_t index = 0; index < sloped.size(); ++index) {
      const Edge &edge = *sloped[index];
      if (!edge.spans(y)) {
        continue;
      }
      if (y == edge.bottom && y < bottom) {
        // Twice where it ends above the shape's foot, so the row's pairs stay pairs.
        crossings.insert(crossings.end(), 2, edge.at(y));
      } else if (edge.endsAt(y) && edge.slope != 0) {
        crossings.push_back(cornered(y, sloped, index));
      } else {
        crossings.push_back(edge.at(y));
      }
    }
    std::sort(crossings.begin(), crossings.end());
    for (size_t index = 1; index < crossings.size(); index += 2) {
      pen.row({roundedUp(crossings[index - 1]), y}, roundedDown(crossings[index]));
    }
  }
}

void wideLine(const Pen &pen, Place from, Place to, int width) {
  const int dx = to.x - from.x;
  const int dy = to.y - from.y;
  if (dx == 0 && dy == 0) {
    pen.dot(from.x, from.y);
    return;
  }
  const double length = std::hypot(dx, dy);
  const double half = (width - 1) / 2.0;
  const double most = roundedUp(half) / length;
  const double least = roundedDown(half) / length;
  const int leftX = roundedDown(least * dy);
  const int rightX = roundedDown(most * dy);
  const int leftY = roundedDown(most * dx);
  const int rightY = roundedDown(least * dx);
  const std::array<Place, 4> corners{{{from.x - leftX, from.y + leftY},
                                      {to.x - leftX, to.y + leftY},
                                      {to.x + rightX, to.y - rightY},
                                      {from.x + rightX, from.y - rightY}}};
  std::vector<Edge> edges;
  edges.reserve(corners.size());
  for (size_t index = 0; index < corners.size(); ++index) {
    edges.emplace_back(corners[index], corners[(index + 1) % corners.size()]);
  }
  fillEdges(pen, edges);
}

void fillPolygon(const Pen &pen, const std::vector<Place> &points) {
  std::vector<Edge> edges;
  for (size_t index = 0; index + 1 < points.size(); ++index) {
    const Place from = points[index];
    const Place to = points[index + 1];
    if (from.y == to.y && index != 0 && from.y == points[index - 1].y) {
      // A level edge going on from another joins it.
      const int before = points[index - 1].x;
      if (to.x > from.x && from.x > before) {
        edges.back().right = to.x;
        continue;
      }
      if (to.x < from.x && from.x < before) {
        edges.back().left = to.x;
        continue;
      }
    }
    edges.emplace_back(from, to);
  }
  const Place first = points.front();
  const Place last = points.back();
  if (last.x != first.x || last.y != first.y) {
    edges.emplace_back(last, first);
  }
  fillEdges(pen, edges);
}

void fillBox(const Pen &pen, Place from, Place to) {
  for (int y = std::max(std::min(from.y, to.y), 0);
       y <= std::min(std::max(from.y, to.y), pen.image.size.height); ++y) {
    pen.row({from.x, y}, to.x);
  }
}

// A quarter of an ellipse from its right end to its top, in steps of 2 from the parity of its axes:
// each next point is the one of three that lies nearest the curve.
class Quarter {
public:
  Quarter(int across, int along) : ended_(across < 0 || along < 0) {
    if (!ended_) {
      a_ = int64_t{across} * across;
      b_ = int64_t{along} * along;
      at_ = {across, along % 2};
      end_ = {across % 2, along};
    }
  }

  // False past the end.
  bool next(Place &point) {
    if (ended_) {
      return false;
    }
    point = at_;
    if (at_.x == end_.x && at_.y == end_.y) {
      ended_ = true;
      return true;
    }
    Place best{at_.x, at_.y + 2};
    if (at_.x > 1) {
      for (const Place other : {Place{at_.x - 2, at_.y + 2}, Place{at_.x - 2, at_.y}}) {
        if (away(best) > away(other)) {
          best = other;
        }
      }
    }
    at_ = best;
    return true;
  }

private:
  [[nodiscard]] int64_t away(Place point) const {
    return std::llabs(a_ * point.y * point.y + b_ * point.x * point.x - a_ * b_);
  }

  int64_t a_ = 0;
  int64_t b_ = 0;
  Place at_;
  Place end_;
  bool ended_;
};

// A half-plane a x + b y + c >= 0, or what several clips leave together.
struct Clip {
  enum class Kind : uint8_t { Plane, All, Any } kind = Kind::Plane;
  double a = 0;
  double b = 0;
  double c = 0;
  std::vector<Clip> parts;
};

// Ends of a row's stretches, +1 where one begins and -1 at its last pixel.
using Ends = std::vector<std::pair<int, int>>;

Ends clipped(const Clip &clip, int left, int y, int right) {
  if (clip.kind == Clip::Kind::Plane) {
    constexpr double kNone = 1e-9;
    const double rest = clip.b * y + clip.c;
    if (std::abs(clip.a) < kNone) {
      if (rest < -kNone) {
        return {};
      }
    } else {
      const double crossing = -rest / clip.a;
      const int from = left;
      if (clip.a * from + clip.b * y + clip.c < kNone) {
        left = static_cast<int>(std::lround(std::max(static_cast<double>(left), crossing)));
      }
      if (clip.a * right + clip.b * y + clip.c < kNone) {
        right = static_cast<int>(std::lround(std::min(static_cast<double>(right), crossing)));
      }
    }
    return left <= right ? Ends{{left, 1}, {right, -1}} : Ends{};
  }
  const Ends first = clipped(clip.parts[0], left, y, right);
  const Ends second = clipped(clip.parts[1], left, y, right);
  Ends out;
  size_t one = 0;
  size_t two = 0;
  int inFirst = 0;
  int inSecond = 0;
  while (one < first.size() || two < second.size()) {
    std::pair<int, int> end;
    if (two == second.size() ||
        (one < first.size() &&
         (first[one].first < second[two].first ||
          (first[one].first == second[two].first && first[one].second > second[two].second)))) {
      end = first[one++];
      inFirst += end.second;
    } else {
      end = second[two++];
      inSecond += end.second;
    }
    const bool open = !out.empty() && out.back().second == 1;
    const bool wanted =
        clip.kind == Clip::Kind::Any ? inFirst > 0 || inSecond > 0 : inFirst > 0 && inSecond > 0;
    if (end.second == 1 ? !open && wanted : open && !wanted) {
      out.push_back(end);
    }
  }
  return out;
}

// The band `width` inside an ellipse that fills `box`, where `clip` leaves it.
void fillEllipse(const Pen &pen, Place from, Place to, int width, const Clip *clip = nullptr) {
  const int across = to.x - from.x;
  const int along = to.y - from.y;
  if (across < 0 || along < 0 || width < 1) {
    return;
  }
  // From here on the box's middle is 0 and a pixel is 2.
  const auto draw = [&](int left, int y, int right) {
    const auto put = [&](int first, int last) {
      pen.row({from.x + (first + across) / 2, from.y + (y + along) / 2},
              from.x + (last + across) / 2);
    };
    if (clip == nullptr) {
      put(left, right);
      return;
    }
    const Ends ends = clipped(*clip, left, y, right);
    for (size_t index = 0; index + 1 < ends.size(); index += 2) {
      put(ends[index].first, ends[index + 1].first);
    }
  };
  Quarter outer(across, along);
  Quarter inner(across - 2 * (width - 1), along - 2 * (width - 1));
  const int middle = across % 2;
  Place edge;
  outer.next(edge);
  int left = middle;
  for (bool more = true; more;) {
    const int y = edge.y;
    const int right = edge.x;
    Place point;
    do {
      more = outer.next(point);
    } while (more && point.y <= y);
    if (more) {
      edge = point;
    }
    int inside = left;
    bool within = false;
    for (within = inner.next(point); within && point.y <= y; within = inner.next(point)) {
      inside = point.x;
    }
    left = within ? point.x : middle;
    for (const int row : {-y, y}) {
      draw(-right, row, -inside);
      if (inside > 0 || inside < right) {
        draw(inside == 0 ? 2 : inside, row, right);
      }
      if (y == 0) {
        break;
      }
    }
  }
}

double sine(double degrees) {
  return std::sin(degrees * std::numbers::pi / 180.0);
}
double cosine(double degrees) {
  return std::cos(degrees * std::numbers::pi / 180.0);
}

struct Angles {
  // Degrees clockwise from the right: 0 <= from < 360, from <= to <= from + 360.
  float from = 0;
  float to = 0;
};

// The part of a filled ellipse between two angles.
void fillSlice(const Pen &pen, Place from, Place to, Angles angles) {
  const int across = to.x - from.x;
  const int along = to.y - from.y;
  const double leftX = across * cosine(angles.from);
  const double rightX = across * cosine(angles.to);
  const double leftY = along * sine(angles.from);
  const double rightY = along * sine(angles.to);
  const Clip clip{
      angles.to - angles.from < 180 ? Clip::Kind::All : Clip::Kind::Any,
      0,
      0,
      0,
      {{Clip::Kind::Plane, -leftY, leftX, 0, {}}, {Clip::Kind::Plane, rightY, -rightX, 0, {}}}};
  fillEllipse(pen, from, to, across + along, &clip);
}

// The clip of an arc whose ends are square to the ellipse, for one at least as wide as high.
Clip arcClip(Size axes, Angles angles) {
  const double a = axes.width;
  const double b = axes.height;
  const float first = angles.from;
  const float last = angles.to;
  const Clip begin{Clip::Kind::Plane,
                   -a * sine(first),
                   b * cosine(first),
                   (a * a - b * b) * std::sin(first * std::numbers::pi / 90.0) / 2.0,
                   {}};
  const Clip end{Clip::Kind::Plane,
                 a * sine(last),
                 -b * cosine(last),
                 (b * b - a * a) * std::sin(last * std::numbers::pi / 90.0) / 2.0,
                 {}};
  const Clip::Kind joint = last - first < 180 ? Clip::Kind::All : Clip::Kind::Any;
  // The half of the ellipse below its middle, or above.
  const auto half = [](bool below) {
    return Clip{Clip::Kind::Plane, 0, below ? 1.0 : -1.0, 0, {}};
  };
  if (std::fmod(first, 180) == 0 || std::fmod(last, 180) == 0) {
    return {joint, 0, 0, 0, {begin, end}};
  }
  const int firstHalf = static_cast<int>(first / 180);
  const int lastHalf = static_cast<int>(last / 180);
  if ((firstHalf + lastHalf) % 2 == 1) {
    return {Clip::Kind::Any,
            0,
            0,
            0,
            {{Clip::Kind::All, 0, 0, 0, {half(firstHalf % 2 == 0), begin}},
             {Clip::Kind::All, 0, 0, 0, {half(lastHalf % 2 == 0), end}}}};
  }
  return {joint, 0, 0, 0, {{joint, 0, 0, 0, {begin, end}}, half(last < 180 || last > 540)}};
}

void mirror(Clip &clip) {
  std::swap(clip.a, clip.b);
  for (Clip &part : clip.parts) {
    mirror(part);
  }
}

Angles normalized(Angles angles) {
  if (angles.to - angles.from >= 360) {
    return {0, 360};
  }
  const auto from = static_cast<float>(std::fmod(
      angles.from < 0 ? 360 - std::fmod(-angles.from, 360) : static_cast<double>(angles.from),
      360));
  const auto to =
      static_cast<float>(from + std::fmod(angles.to < from ? 360 - std::fmod(from - angles.to, 360)
                                                           : static_cast<double>(angles.to - from),
                                          360));
  return {from, to};
}

void drawArc(const Pen &pen, Place from, Place to, Angles angles, int width) {
  const int across = to.x - from.x;
  const int along = to.y - from.y;
  if (across >= along) {
    const Clip clip = arcClip({across, along}, angles);
    fillEllipse(pen, from, to, width, &clip);
    return;
  }
  Clip clip = arcClip({along, across}, normalized({90 - angles.to, 90 - angles.from}));
  mirror(clip);
  fillEllipse(pen, from, to, width, &clip);
}

// The outline's colour; none for one the inside already covers.
std::optional<Colour> outlined(const Paint &paint) {
  return paint.outline != paint.fill && paint.width != 0 ? paint.outline : std::nullopt;
}

} // namespace

void drawPolygon(Image &image, std::span<const Point> points, const Paint &paint) {
  const std::vector<Place> places = whole(points);
  if (places.empty()) {
    return;
  }
  if (paint.fill) {
    fillPolygon({image, *paint.fill}, places);
  }
  const auto outline = outlined(paint);
  if (!outline) {
    return;
  }
  // Inside the shape only: a line about each side, twice as wide, cut to it.
  Image shape(image.size, 1);
  if (paint.width > 1) {
    fillPolygon({shape, {255}}, places);
  }
  const Pen pen{image, *outline, paint.width > 1 ? &shape : nullptr};
  for (size_t index = 0; index < places.size(); ++index) {
    const Place next = places[(index + 1) % places.size()];
    if (paint.width == 1) {
      thinLine(pen, places[index], next);
    } else {
      wideLine(pen, places[index], next, paint.width * 2 - 1);
    }
  }
}

void drawRectangle(Image &image, Edges box, const Paint &paint) {
  const Place from = whole({box.left, box.top});
  const Place to = whole({box.right, box.bottom});
  if (paint.fill) {
    fillBox({image, *paint.fill}, from, to);
  }
  const auto outline = outlined(paint);
  if (!outline) {
    return;
  }
  const Pen pen{image, *outline};
  const int top = std::min(from.y, to.y);
  const int bottom = std::max(from.y, to.y);
  for (int inset = 0; inset < paint.width; ++inset) {
    pen.row({from.x, top + inset}, to.x);
    pen.row({from.x, bottom - inset}, to.x);
    for (const int x : {to.x - inset, from.x + inset}) {
      thinLine(pen, {x, top + paint.width}, {x, bottom - paint.width + 1});
    }
  }
}

void drawEllipse(Image &image, Edges box, const Paint &paint) {
  const Place from = whole({box.left, box.top});
  const Place to = whole({box.right, box.bottom});
  if (paint.fill) {
    fillEllipse({image, *paint.fill}, from, to, to.x - from.x + to.y - from.y);
  }
  if (const auto outline = outlined(paint)) {
    fillEllipse({image, *outline}, from, to, paint.width);
  }
}

void drawRoundedRectangle(Image &image, Edges box, double radius, const Paint &paint) {
  if (box.right < box.left || box.bottom < box.top) {
    throw std::invalid_argument("a rounded rectangle of no size");
  }
  double side = std::min({box.right - box.left, box.bottom - box.top, radius * 2});
  const double left = std::nearbyint(box.left);
  const double top = std::nearbyint(box.top);
  const double right = std::nearbyint(box.right);
  const double bottom = std::nearbyint(box.bottom);
  const bool fullX = side >= right - left - 1;
  if (fullX) {
    side = right - left;
  }
  const bool fullY = side >= bottom - top - 1;
  if (fullY) {
    side = bottom - top;
  }
  if (fullX && fullY) {
    drawEllipse(image, box, paint);
    return;
  }
  if (side == 0) {
    drawRectangle(image, box, paint);
    return;
  }
  const auto corner = std::floor(side / 2);
  struct Corner {
    Point from;
    Point to;
    Angles angles;
  };
  std::vector<Corner> corners;
  if (fullX) {
    corners = {{{left, top}, {left + side, top + side}, {180, 360}},
               {{left, bottom - side}, {left + side, bottom}, {0, 180}}};
  } else if (fullY) {
    corners = {{{left, top}, {left + side, top + side}, {90, 270}},
               {{right - side, top}, {right, top + side}, {270, 450}}};
  } else {
    corners = {{{left, top}, {left + side, top + side}, {180, 270}},
               {{right - side, top}, {right, top + side}, {270, 360}},
               {{right - side, bottom - side}, {right, bottom}, {0, 90}},
               {{left, bottom - side}, {left + side, bottom}, {90, 180}}};
  }
  const double inner = corner + 1;
  if (paint.fill) {
    const Pen pen{image, *paint.fill};
    const auto fillFrom = [&](Point from, Point to) {
      fillBox(pen, whole(from), whole(to));
    };
    for (const Corner &one : corners) {
      fillSlice(pen, whole(one.from), whole(one.to), one.angles);
    }
    if (fullX) {
      fillFrom({left, top + inner}, {right, bottom - inner});
    } else if (right - inner >= left + inner) {
      fillFrom({left + inner, top}, {right - inner, bottom});
    }
    if (!fullX && !fullY) {
      fillFrom({left, top + inner}, {left + corner, bottom - inner});
      fillFrom({right - corner, top + inner}, {right, bottom - inner});
    }
  }
  if (const auto outline = outlined(paint)) {
    const Pen pen{image, *outline};
    const auto fillFrom = [&](Point from, Point to) {
      fillBox(pen, whole(from), whole(to));
    };
    const double inset = paint.width - 1;
    for (const Corner &one : corners) {
      drawArc(pen, whole(one.from), whole(one.to), one.angles, paint.width);
    }
    if (!fullX) {
      fillFrom({left + inner, top}, {right - inner, top + inset});
      fillFrom({left + inner, bottom - inset}, {right - inner, bottom});
    }
    if (!fullY) {
      fillFrom({left, top + inner}, {left + inset, bottom - inner});
      fillFrom({right - inset, top + inner}, {right, bottom - inner});
    }
  }
}

void drawLine(Image &image, std::span<const Point> points, Colour colour, int width) {
  const std::vector<Place> places = whole(points);
  const Pen pen{image, colour};
  for (size_t index = 0; index + 1 < places.size(); ++index) {
    if (width == 1) {
      thinLine(pen, places[index], places[index + 1]);
    } else if (width > 1) {
      wideLine(pen, places[index], places[index + 1], width);
    }
  }
  if (width == 1 && places.size() > 1) {
    pen.dot(places.back().x, places.back().y);
  }
}

void drawMask(Image &image, const Image &mask, Place at, Colour colour) {
  if (mask.channels != 1) {
    throw std::invalid_argument("a mask of more than one channel");
  }
  const bool clears = image.channels == 2 || image.channels == 4;
  for (int y = std::max(at.y, 0); y < std::min(at.y + mask.size.height, image.size.height); ++y) {
    for (int x = std::max(at.x, 0); x < std::min(at.x + mask.size.width, image.size.width); ++x) {
      const uint8_t share = *mask.at(x - at.x, y - at.y);
      uint8_t *pixel = image.at(x, y);
      for (int index = 0; index < image.channels; ++index) {
        // A clear pixel has no colour of its own to mix with.
        const bool whole =
            clears && index != image.channels - 1 && share != 0 && pixel[image.channels - 1] == 0;
        pixel[index] = mixed(whole ? 255 : share, pixel[index], colour[static_cast<size_t>(index)]);
      }
    }
  }
}

} // namespace z3d::setup
