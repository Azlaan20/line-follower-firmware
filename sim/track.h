// Tracks drawn by a turtle: straights, arcs, corners, crossings, branches and gaps.
#pragma once
#include <string>
#include <vector>

#include "linecore.h"
#include "num.h"

namespace sim {

struct Point {
  double x, y;
};

struct Segment {
  Point a, b;
};

struct TrueJunction {
  double s;  // way along the path, in m
  Point at;
  lf::JunctionKind kind;
  lf::Move move;
};

struct Track {
  std::vector<Segment> ink;       // everything that is black
  std::vector<Point> path;        // the way the robot should take, including gaps
  std::vector<double> path_s;     // length up to each point
  std::vector<TrueJunction> junctions;
  std::vector<lf::Move> route;
  std::vector<Point> dirt;        // dark spots beside the line
  double line_end = -1;           // permanent loss: ink stops here
  double half_width = 0.0095;     // 19 mm tape
  double dirt_radius = 0.004;

  double length() const { return path_s.empty() ? 0 : path_s.back(); }
  double distance(Point p) const;
  void index();  // after building
  void clear();

 private:
  static constexpr double kCell = 0.05;
  std::vector<std::vector<int>> cells_;
  double x0_ = 0, y0_ = 0;
  int nx_ = 0, ny_ = 0;
};

enum class Family { Straight, Curves, Corners, Crossings, Junctions, Mixed, Course };
constexpr int kFamilies = 7;
const char* name(Family f);

// The same seed always gives the same track. `gaps` adds short breaks in the line.
Track make_track(Family family, uint64_t seed, bool gaps, bool ends, bool dirt);

// Fixed track that fits the route in the firmware: straight on, right, left, stop.
Track demo_track();

double segment_distance(const Segment& s, Point p);

}  // namespace sim
