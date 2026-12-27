#include "track.h"

#include <algorithm>

namespace sim {

const char* name(Family f) {
  static const char* const names[] = {"straight",  "curves", "corners", "crossings",
                                      "junctions", "mixed",  "course"};
  return names[static_cast<int>(f)];
}

double segment_distance(const Segment& s, Point p) {
  const double dx = s.b.x - s.a.x, dy = s.b.y - s.a.y;
  const double l2 = dx * dx + dy * dy;
  double t = l2 > 0 ? ((p.x - s.a.x) * dx + (p.y - s.a.y) * dy) / l2 : 0;
  t = std::min(1.0, std::max(0.0, t));
  const double ex = p.x - s.a.x - t * dx, ey = p.y - s.a.y - t * dy;
  return std::sqrt(ex * ex + ey * ey);
}

void Track::clear() { *this = Track(); }

void Track::index() {
  double x1 = -1e9, y1 = -1e9;
  x0_ = y0_ = 1e9;
  for (const Segment& s : ink)
    for (Point p : {s.a, s.b}) {
      x0_ = std::min(x0_, p.x - 0.1);
      y0_ = std::min(y0_, p.y - 0.1);
      x1 = std::max(x1, p.x + 0.1);
      y1 = std::max(y1, p.y + 0.1);
    }
  nx_ = static_cast<int>((x1 - x0_) / kCell) + 1;
  ny_ = static_cast<int>((y1 - y0_) / kCell) + 1;
  cells_.assign(static_cast<size_t>(nx_ * ny_), {});
  for (int i = 0; i < static_cast<int>(ink.size()); ++i) {
    const Segment& s = ink[static_cast<size_t>(i)];
    const double r = 0.03;
    const int cx0 = static_cast<int>((std::min(s.a.x, s.b.x) - r - x0_) / kCell);
    const int cx1 = static_cast<int>((std::max(s.a.x, s.b.x) + r - x0_) / kCell);
    const int cy0 = static_cast<int>((std::min(s.a.y, s.b.y) - r - y0_) / kCell);
    const int cy1 = static_cast<int>((std::max(s.a.y, s.b.y) + r - y0_) / kCell);
    for (int cy = std::max(0, cy0); cy <= std::min(ny_ - 1, cy1); ++cy)
      for (int cx = std::max(0, cx0); cx <= std::min(nx_ - 1, cx1); ++cx)
        cells_[static_cast<size_t>(cy * nx_ + cx)].push_back(i);
  }
}

double Track::distance(Point p) const {
  double d = 1.0;
  const double fx = (p.x - x0_) / kCell, fy = (p.y - y0_) / kCell;
  if (fx >= 0 && fy >= 0 && fx < nx_ && fy < ny_)
    for (int i : cells_[static_cast<size_t>(static_cast<int>(fy) * nx_ + static_cast<int>(fx))])
      d = std::min(d, segment_distance(ink[static_cast<size_t>(i)], p));
  for (const Point& q : dirt) {
    const double dx = p.x - q.x, dy = p.y - q.y;
    d = std::min(d, std::sqrt(dx * dx + dy * dy) - dirt_radius + half_width);
  }
  return d;
}

namespace {

class Turtle {
 public:
  explicit Turtle(Track& t) : t_(t) {
    t_.path.push_back({0, 0});
    t_.path_s.push_back(0);
  }

  void straight(double length, bool ink = true) {
    const Point b = {x_ + length * cosine(h_), y_ + length * sine(h_)};
    if (ink) t_.ink.push_back({{x_, y_}, b});
    move_to(b);
  }

  void arc(double radius, double angle) {  // positive angle: to the left
    const int n = std::max(2, static_cast<int>(std::fabs(angle) * radius / 0.01));
    const double step = angle / n;
    const double chord = 2 * radius * sine(std::fabs(step) / 2);
    for (int i = 0; i < n; ++i) {
      h_ = wrap(h_ + step / 2);
      straight(chord);
      h_ = wrap(h_ + step / 2);
    }
  }

  // A crossing line at this place. `left` and `right`: it reaches to that side.
  void junction(bool left, bool right, bool ahead, lf::Move move) {
    using K = lf::JunctionKind;
    const K kind = !ahead && left != right ? (left ? K::CornerLeft : K::CornerRight)
                   : left && right         ? (ahead ? K::Cross : K::Tee)
                                           : (left ? K::SideLeft : K::SideRight);
    t_.junctions.push_back({t_.path_s.back(), {x_, y_}, kind, move});
    if (ahead || left == right) t_.route.push_back(move);
    if (left && move != lf::Move::Left) stub(kPi / 2);
    if (right && move != lf::Move::Right) stub(-kPi / 2);
    if (ahead && move != lf::Move::Straight) stub(0);
    if (move == lf::Move::Left) h_ = wrap(h_ + kPi / 2);
    if (move == lf::Move::Right) h_ = wrap(h_ - kPi / 2);
  }

  // No place where the way comes close to itself or to another branch.
  bool clean() const {
    const auto& p = t_.path;
    for (size_t i = 0; i + 1 < p.size(); ++i)
      for (size_t j = i + 1; j + 1 < p.size(); ++j) {
        if (t_.path_s[j] - t_.path_s[i + 1] < 0.45) continue;
        if (segment_distance({p[i], p[i + 1]}, p[j]) < kRoom ||
            segment_distance({p[j], p[j + 1]}, p[i]) < kRoom ||
            segment_distance({p[i], p[i + 1]}, p[j + 1]) < kRoom ||
            cross({p[i], p[i + 1]}, {p[j], p[j + 1]}))
          return false;
      }
    for (size_t a = 0; a < stubs_.size(); ++a)
      for (size_t b = a + 1; b < stubs_.size(); ++b)
        if (stubs_[b].s - stubs_[a].s > 0.1 && (cross(stubs_[a].seg, stubs_[b].seg) ||
                                              segment_distance(stubs_[a].seg, stubs_[b].seg.b) < kRoom ||
                                              segment_distance(stubs_[b].seg, stubs_[a].seg.b) < kRoom))
          return false;
    for (const auto& st : stubs_)
      for (size_t i = 0; i + 1 < p.size(); ++i) {
        const double away = std::min(std::fabs(t_.path_s[i] - st.s), std::fabs(t_.path_s[i + 1] - st.s));
        if (t_.path_s[i] <= st.s && t_.path_s[i + 1] >= st.s) continue;
        if (away < 0.25) continue;
        const Segment seg = {p[i], p[i + 1]};
        if (segment_distance(seg, st.seg.b) < kRoom || segment_distance(st.seg, p[i]) < kRoom ||
            segment_distance(st.seg, p[i + 1]) < kRoom || cross(seg, st.seg))
          return false;
      }
    return true;
  }

 private:
  static constexpr double kRoom = 0.16;
  struct Stub {
    Segment seg;
    double s;
  };
  static double side(Point a, Point b, Point c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
  }
  static bool cross(const Segment& u, const Segment& v) {
    return side(u.a, u.b, v.a) * side(u.a, u.b, v.b) < 0 &&
           side(v.a, v.b, u.a) * side(v.a, v.b, u.b) < 0;
  }
  void stub(double turn) {
    const double h = h_ + turn;
    const Segment s = {{x_, y_}, {x_ + 0.22 * cosine(h), y_ + 0.22 * sine(h)}};
    t_.ink.push_back(s);
    stubs_.push_back({s, t_.path_s.back()});
  }
  void move_to(Point b) {
    const double dx = b.x - x_, dy = b.y - y_;
    t_.path_s.push_back(t_.path_s.back() + std::sqrt(dx * dx + dy * dy));
    t_.path.push_back(b);
    x_ = b.x;
    y_ = b.y;
  }
  Track& t_;
  std::vector<Stub> stubs_;
  double x_ = 0, y_ = 0, h_ = 0;
};

using lf::Move;

// The 2023 sketch for the left track has its decisions written into the code. These are the ways it
// takes at its first crossings and right branches, so the "course" tracks fit it.
constexpr Move kOldCross[] = {Move::Straight, Move::Straight, Move::Right, Move::Straight, Move::Right};
constexpr Move kOldRight[] = {Move::Right, Move::Straight, Move::Right, Move::Right};

void random_junction(Turtle& t, Random& r) {
  const Move moves[] = {Move::Straight, Move::Left, Move::Right};
  switch (r.pick(4)) {
    case 0:
      t.junction(true, true, true, moves[r.pick(3)]);
      break;
    case 1:
      t.junction(true, false, true, moves[r.pick(2)]);
      break;
    case 2:
      t.junction(false, true, true, moves[r.pick(2) * 2]);
      break;
    default:
      t.junction(true, true, false, moves[1 + r.pick(2)]);
  }
}

void curve(Turtle& t, Random& r) {
  // One draw per line: C++ leaves the order open inside an expression, and compilers differ.
  const int side = r.chance(0.5) ? 1 : -1;
  const double angle = r.range(0.4, 2.2);
  const double radius = r.range(0.15, 0.6);
  t.arc(radius, side * angle);
}

bool build(Track& track, Family family, Random& r, bool gaps, bool ends) {
  track.clear();
  Turtle t(track);
  t.straight(0.4);
  int crosses = 0, rights = 0;
  const auto maybe_gap = [&] {
    if (gaps) {
      t.straight(r.range(0.02, 0.07), false);
      t.straight(r.range(0.25, 0.4));
    }
  };
  if (family == Family::Straight) {
    for (int i = 0; i < 3; ++i) {
      t.straight(r.range(0.5, 1.2));
      maybe_gap();
    }
  } else {
    const int parts = 5 + r.pick(3);
    for (int i = 0; i < parts; ++i) {
      Family kind = family;
      if (family == Family::Mixed) {
        const Family all[] = {Family::Curves, Family::Corners, Family::Crossings, Family::Junctions};
        kind = all[r.pick(4)];
      }
      switch (kind) {
        case Family::Curves:
          curve(t, r);
          break;
        case Family::Corners: {
          const bool left = r.chance(0.5);
          t.junction(left, !left, false, left ? Move::Left : Move::Right);
          break;
        }
        case Family::Crossings:
          t.junction(true, true, true, Move::Straight);
          break;
        case Family::Course:
          if (r.chance(0.35)) {
            curve(t, r);
          } else if (r.chance(0.5) && crosses < 5) {
            t.junction(true, true, true, kOldCross[crosses++]);
          } else if (rights < 4) {
            t.junction(false, true, true, kOldRight[rights++]);
          }
          break;
        default:
          random_junction(t, r);
      }
      t.straight(r.range(0.3, 0.7));
      if (r.chance(0.6)) maybe_gap();
    }
  }
  if (ends) {
    // The line stops for good. The way goes on for the measurement only.
    track.line_end = track.length();
    t.straight(1.5, false);
  } else {
    t.straight(0.3);
  }
  return t.clean();
}

}  // namespace

Track demo_track() {
  Track track;
  Turtle t(track);
  t.straight(0.5);
  t.junction(true, true, true, Move::Straight);
  t.straight(0.4);
  t.arc(0.35, 0.8);
  t.straight(0.3);
  t.junction(false, true, true, Move::Right);
  t.straight(0.5);
  t.junction(false, true, false, Move::Right);
  t.straight(0.4);
  t.junction(true, false, true, Move::Left);
  t.straight(0.3);
  t.arc(0.25, -1.2);
  t.straight(0.3);
  t.junction(true, true, true, Move::Stop);
  t.straight(0.3);
  track.index();
  return track;
}

Track make_track(Family family, uint64_t seed, bool gaps, bool ends, bool dirt) {
  Track track;
  Random r(seed * 1000003ull + static_cast<uint64_t>(family) * 7919ull);
  while (!build(track, family, r, gaps, ends)) {
  }
  if (dirt) {
    // Spots 8 mm wide, 28 to 34 mm beside the line: they make patterns that no line can make.
    for (size_t i = 0; i + 1 < track.path.size(); ++i) {
      const Point a = track.path[i], b = track.path[i + 1];
      const double dx = b.x - a.x, dy = b.y - a.y, l = std::sqrt(dx * dx + dy * dy);
      if (l < 0.25) continue;
      const int n = 1 + r.pick(3);
      for (int k = 0; k < n; ++k) {
        const double u = r.range(0.35, 0.8);
        const int side = r.chance(0.5) ? 1 : -1;
        const double d = side * r.range(0.028, 0.034);
        track.dirt.push_back({a.x + u * dx - d * dy / l, a.y + u * dy + d * dx / l});
      }
    }
  }
  track.index();
  return track;
}

}  // namespace sim
