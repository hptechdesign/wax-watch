#include "logo.hpp"
#include "draw.hpp"

#include <cmath>
#include <vector>

using namespace draw;

namespace
{
  struct P
  {
    float x, y;
  };

  // The hill line in unit coordinates (x -1..1, y down; the ground is at 0.35):
  // a wave rising from the left, curling over into a little valley, then a
  // rounded peak that falls away to the right.
  const P HILL[] = {
      {-1.00f, 0.35f}, {-0.88f, 0.02f}, {-0.70f, -0.22f}, {-0.50f, -0.30f}, {-0.34f, -0.24f},
      {-0.24f, -0.10f}, {-0.12f, -0.02f}, {0.02f, -0.22f}, {0.16f, -0.52f}, {0.28f, -0.72f},
      {0.38f, -0.74f}, {0.48f, -0.60f}, {0.66f, -0.26f}, {0.84f, 0.06f}, {1.00f, 0.35f},
  };

  // The curl of the wave turning down into the trees
  const P CURL[] = {{-0.50f, -0.30f}, {-0.58f, -0.18f}, {-0.56f, -0.04f}, {-0.46f, 0.04f}};

  // Pines: x position and height (unit), in two groups like the original
  const P TREES[] = {
      {-0.72f, 0.52f}, {-0.57f, 0.74f}, {-0.42f, 0.58f}, {-0.29f, 0.42f},
      {0.00f, 0.50f}, {0.15f, 0.72f}, {0.31f, 0.88f}, {0.46f, 0.66f}, {0.60f, 0.46f},
  };

  // Catmull-Rom spline through the points, drawn as a thick line with round joins
  void spline(PicoGraphics &g, const P *pts, int n, int cx, int cy, float s, int thick)
  {
    auto at = [&](int i) { return pts[i < 0 ? 0 : (i >= n ? n - 1 : i)]; };
    Point prev(cx + (int)std::lround(pts[0].x * s), cy + (int)std::lround(pts[0].y * s));
    for (int i = 0; i < n - 1; ++i)
    {
      P p0 = at(i - 1), p1 = at(i), p2 = at(i + 1), p3 = at(i + 2);
      for (int k = 1; k <= 6; ++k)
      {
        float t = k / 6.0f, t2 = t * t, t3 = t2 * t;
        float x = 0.5f * (2 * p1.x + (-p0.x + p2.x) * t + (2 * p0.x - 5 * p1.x + 4 * p2.x - p3.x) * t2 + (-p0.x + 3 * p1.x - 3 * p2.x + p3.x) * t3);
        float y = 0.5f * (2 * p1.y + (-p0.y + p2.y) * t + (2 * p0.y - 5 * p1.y + 4 * p2.y - p3.y) * t2 + (-p0.y + 3 * p1.y - 3 * p2.y + p3.y) * t3);
        Point p(cx + (int)std::lround(x * s), cy + (int)std::lround(y * s));
        if (thick > 1)
        {
          g.thick_line(prev, p, thick);
          g.circle(p, thick / 2);
        }
        else
          g.line(prev, p);
        prev = p;
      }
    }
  }

  // A pine: three stacked tiers on a short trunk
  void pine(PicoGraphics &g, float x, float base, float h)
  {
    float trunk_h = h * 0.12f, trunk_w = std::fmax(1.0f, h * 0.09f);
    g.rectangle(pimoroni::Rect((int)std::lround(x - trunk_w / 2), (int)std::lround(base - trunk_h),
                               (int)std::lround(trunk_w), (int)std::lround(trunk_h) + 1));
    for (int i = 0; i < 3; ++i)
    {
      float bottom = base - trunk_h - i * h * 0.27f;
      float top = i == 2 ? base - h : bottom - h * 0.42f;
      float half = h * (0.23f - i * 0.045f);
      g.triangle(Point((int)std::lround(x - half), (int)std::lround(bottom)),
                 Point((int)std::lround(x + half), (int)std::lround(bottom)),
                 Point((int)std::lround(x), (int)std::lround(top)));
    }
  }
}

void logo::mark(PicoGraphics &g, int cx, int cy, float half_w, const Colour &ink, const Colour &tree)
{
  const float s = half_w;
  int thick = (int)std::lround(s * 0.07f);
  if (thick < 1)
    thick = 1;
  pen(g, ink);
  spline(g, HILL, sizeof(HILL) / sizeof(HILL[0]), cx, cy, s, thick);
  spline(g, CURL, sizeof(CURL) / sizeof(CURL[0]), cx, cy, s, thick);

  pen(g, tree);
  float ground = cy + 0.35f * s;
  for (const P &t : TREES)
    pine(g, cx + t.x * s, ground, t.y * s);
}
