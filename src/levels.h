// levels.h - the 20 boards. Places are inside the field: x 0..780, y 0..786, down is more. Two pegs never sit on top of each other: put() leaves
// out what does not fit, so a pattern may cross another one.
// SPDX-License-Identifier: MIT
#pragma once
#include "rules.h"

namespace pz {

constexpr float FieldW = 780, FieldH = 786, BallR = 11, PegR = 14, BrickHalf = 16, BrickR = 11;      // a brick is a line of 2 * BrickHalf, BrickR thick
constexpr int Levels = 20, Worlds = 5;
constexpr float Tau = 6.2831853f;

struct Peg
{
    enum Kind { Plain, Target, Power, Bonus };
    float x = 0, y = 0, ang = 0; bool brick = false; int kind = Plain; bool lit = false, gone = false;
    int moves = 0; float hx = 0, hy = 0, speed = 0, phase = 0, reach = 0;      // 0 stands still, 1 goes round (hx, hy), 2 slides left and right of hx
    float vx = 0, vy = 0;
    void place(double t)
    {
        if (moves == 1) { const float a = phase + speed * (float)t, c = std::cos(a), s = std::sin(a); x = hx + reach * c; y = hy + reach * s; vx = -s * reach * speed; vy = c * reach * speed; if (brick) ang = a + Tau / 4; }
        if (moves == 2) { const float a = phase + speed * (float)t; x = hx + reach * std::sin(a); y = hy; vx = std::cos(a) * reach * speed; }
    }
};

inline float segment(float px, float py, float ax, float ay, float bx, float by, float& nx, float& ny)      // how far from a line, and from which side
{
    const float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy, t = l > 0 ? std::max(0.f, std::min(1.f, ((px - ax) * dx + (py - ay) * dy) / l)) : 0; nx = px - ax - t * dx; ny = py - ay - t * dy;
    return std::sqrt(nx * nx + ny * ny);
}
inline float distance(const Peg& p, float x, float y, float& nx, float& ny)      // from the middle of the ball to the middle (or the middle line) of a peg
{
    if (!p.brick) { nx = x - p.x; ny = y - p.y; return std::sqrt(nx * nx + ny * ny); }
    const float c = std::cos(p.ang) * BrickHalf, s = std::sin(p.ang) * BrickHalf; return segment(x, y, p.x - c, p.y - s, p.x + c, p.y + s, nx, ny);
}
inline float space(const Peg& a, const Peg& b)               // free room between two pegs
{
    float best = 1e9f, u, v; for (int k = -1; k <= 1; ++k) { const float r = b.brick ? BrickHalf * (float)k : 0; best = std::min(best, distance(a, b.x + r * std::cos(b.ang), b.y + r * std::sin(b.ang), u, v)); }
    return best - (a.brick ? BrickR : PegR) - (b.brick ? BrickR : PegR);
}

class Board
{
public:
    std::vector<Peg> pegs;
    static const char* name(int l) { static const char* n[Levels] = { "First Crate", "Slow Wave", "On the Record", "Stairwell", "Equalizer", "Diamonds", "Run-Out Groove", "Cross Fade", "Hourglass", "Turntable", "Heartbeat", "Arches", "Cassette", "Arrows", "Double Helix", "Ring Planet", "Skyline", "Clockwork", "Flower", "Last Crate" }; return n[l]; }

    explicit Board(int l) { make(l); for (auto& p : pegs) p.place(0); }

private:
    void put(float x, float y) { Peg p; p.x = x; p.y = y; add(p); }
    void bar(float x, float y, float a) { Peg p; p.brick = true; p.x = x; p.y = y; p.ang = a; add(p); }
    void add(const Peg& p) { if (p.x < 22 || p.x > FieldW - 22 || p.y < 150 || p.y > 664) return; for (auto& o : pegs) if (space(o, p) < 3) return; pegs.push_back(p); }
    void round(float x, float y, float r, int n, float speed = 0, float from = 0, bool bars = false)
    {
        for (int i = 0; i < n; ++i) { Peg p; p.brick = bars; p.phase = from + Tau * (float)i / (float)n; p.hx = x; p.hy = y; p.reach = r; p.speed = speed; p.moves = 1; p.place(0); if (speed == 0) p.moves = 0; if (p.moves) pegs.push_back(p); else add(p); }
    }
    void slide(float y, float gap, int n, float reach, float speed, float phase = 0) { for (int i = 0; i < n; ++i) { Peg p; p.moves = 2; p.hx = FieldW / 2 + ((float)i - (float)(n - 1) / 2) * gap; p.hy = y; p.reach = reach; p.speed = speed; p.phase = phase; p.place(0); pegs.push_back(p); } }
    void line(float x0, float y0, float x1, float y1, int n, bool bars = false) { const float a = std::atan2(y1 - y0, x1 - x0); for (int i = 0; i < n; ++i) { const float t = n > 1 ? (float)i / (float)(n - 1) : 0; if (bars) bar(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, a); else put(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t); } }

    void make(int l)
    {
        const float M = FieldW / 2;
        switch (l)
        {
        case 0: for (int r = 0; r < 8; ++r) for (int c = 0; c < 9 - r % 2; ++c) put(70 + 80 * (float)c + (r % 2 ? 40.f : 0.f), 210 + 60 * (float)r); break;
        case 1: for (int r = 0; r < 5; ++r) for (int c = 0; c < 16; ++c) put(42 + 46.4f * (float)c, 250 + 88 * (float)r + 42 * std::sin((float)c * .62f + (float)r * .5f)); break;
        case 2: for (int k = 0; k < 4; ++k) round(M, 415, 60 + 58 * (float)k, 8 + 8 * k); for (int s = -1; s <= 1; s += 2) for (int r = 0; r < 4; ++r) put(M + (float)s * 340, 190 + 145 * (float)r); break;
        case 3: for (int r = 0; r < 5; ++r) { const bool left = r % 2; const float y = 220 + 88 * (float)r; for (int k = 0; k < 8; ++k) { const float x = 60 + 60 * (float)k, X = left ? FieldW - x : x; if (k % 2) put(X, y + 7 * (float)k - 26); bar(X, y + 7 * (float)k, left ? -.12f : .12f); } } line(700, 190, 700, 330, 4); line(80, 340, 80, 400, 2); break;
        case 4: for (int c = 0; c < 13; ++c) { static const int h[] = { 3, 5, 8, 6, 4, 7, 10, 7, 5, 8, 6, 4, 3 }; for (int k = 0; k < h[c]; ++k) put(54 + 56 * (float)c, 650 - 46 * (float)k); } for (int c = 0; c < 13; c += 2) bar(54 + 56 * (float)c, 650 - 46 * 10.f + (c == 6 ? -34.f : 0.f), 0); break;
        case 5: for (int d = 0; d < 5; ++d) { const float x = 130 + 260 * (float)(d < 3 ? d : d - 3) + (d > 2 ? 130.f : 0.f), y = d < 3 ? 290.f : 520.f; for (int k = 0; k < 4; ++k) { const float a = Tau * (float)k / 4, b = a + Tau / 4; for (int i = 0; i < 4; ++i) { const float t = (float)i / 4; put(x + 100 * (std::cos(a) * (1 - t) + std::cos(b) * t), y + 100 * (std::sin(a) * (1 - t) + std::sin(b) * t)); } } put(x, y); } line(40, 560, 110, 640, 3); line(740, 560, 670, 640, 3); break;
        case 6: for (int k = 0; k < 74; ++k) { const float t = 1.7f + 2.02f * std::sqrt((float)k * 3.1f); put(M + 11.6f * t * std::cos(t), 415 + 8.6f * t * std::sin(t)); } round(M, 415, 262, 34); for (int s = -1; s <= 1; s += 2) line(M + (float)s * 350, 200, M + (float)s * 350, 620, 6); break;
        case 7: for (int r = 0; r < 6; ++r) slide(215 + 84 * (float)r, 66, 10 - r % 2, 48, r % 2 ? -.9f : .9f, (float)r); break;
        case 8: for (int k = 0; k < 11; ++k) { const float t = (float)k / 10; for (int s = -1; s <= 1; s += 2) { put(M + (float)s * (330 - 270 * t), 190 + 220 * t); put(M + (float)s * (60 + 270 * t), 420 + 230 * t); } } for (int r = 0; r < 4; ++r) for (int c = 0; c <= r; ++c) { put(M + 54 * ((float)c - (float)r / 2), 500 + 48 * (float)r); if (r) put(M + 58 * ((float)c - (float)r / 2), 348 - 50 * (float)r); } for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; ++k) bar(M + (float)s * (240 + 40 * (float)k), 420, 0); break;
        case 9: round(M, 420, 70, 8, -1.1f); round(M, 420, 135, 16, .55f); round(M, 420, 205, 26); for (int s = -1; s <= 1; s += 2) { line(M + (float)s * 262, 200, M + (float)s * 350, 330, 4); line(M + (float)s * 262, 640, M + (float)s * 350, 510, 4); bar(M + (float)s * 350, 420, Tau / 4); } break;
        case 10: for (int q = 0; q < 2; ++q) for (int k = 0; k < (q ? 24 : 40); ++k) { const float t = Tau * ((float)k + .5f) / (q ? 24 : 40), z = q ? 9.2f : 16.4f, s = std::sin(t); put(M + z * 16 * s * s * s, 390 - z * (13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t))); } for (int s = -1; s <= 1; s += 2) { line(M + (float)s * 340, 420, M + (float)s * 180, 650, 7); put(M + (float)s * 350, 200); } put(M, 380); put(M - 50, 350); put(M + 50, 350); break;
        case 11: for (int r = 0; r < 3; ++r) for (int c = 0; c < 3 - r % 2; ++c) { const float x = 140 + 250 * (float)c + (r % 2 ? 125.f : 0.f), y = 330 + 155 * (float)r; for (int k = 0; k < 7; ++k) { const float a = Tau / 2 + Tau / 2 * (float)k / 6; bar(x + 98 * std::cos(a), y + 98 * std::sin(a), a + Tau / 4); } for (int k = 0; k < 3; ++k) put(x + 40 * (float)(k - 1), y - (k == 1 ? 34.f : 8.f)); } break;
        case 12: line(74, 215, 706, 215, 14, true); line(74, 625, 706, 625, 14, true); line(50, 262, 50, 582, 8, true); line(730, 262, 730, 582, 8, true); pegs.erase(std::remove_if(pegs.begin(), pegs.end(), [](const Peg& p) { return (p.y < 230 && std::fabs(p.x - 390) < 170) || (p.y > 610 && std::fabs(p.x - 390) < 100); }), pegs.end()); round(230, 430, 78, 10, .9f); round(550, 430, 78, 10, .9f); put(230, 430); put(550, 430); line(310, 300, 470, 300, 4); line(330, 540, 450, 540, 3); line(390, 370, 390, 490, 3); break;
        case 13: for (int r = 0; r < 5; ++r) for (int k = 0; k < 8; ++k) for (int s = -1; s <= 1; s += 2) { const float x = M + (float)s * 46 * (float)k, y = 330 + 76 * (float)r - 22 * (float)k; if (r % 2) put(x, y); else if (k % 3 != 2) put(x, y); else bar(x, y, (float)s * -.44f); } break;
        case 14: for (int k = 0; k < 24; ++k) { const float x = 40 + 30.4f * (float)k, y = 170 * std::sin((float)k * .39f); put(x, 420 + y); put(x, 420 - y); if (k % 4 == 0) line(x, 420 - y * .5f, x, 420 + y * .5f, 3); } line(60, 640, 720, 640, 8); line(130, 190, 650, 190, 5); break;
        case 15: for (int k = 0; k < 3; ++k) round(M, 410, 44 + 46 * (float)k, 6 + 7 * k); for (int k = 0; k < 40; ++k) { const float a = Tau * (float)k / 40, c = std::cos(a) * 330, s = std::sin(a) * 74; put(M + c * .94f + s * .34f, 410 - c * .34f + s * .94f); } for (int k = 0; k < 6; ++k) { put(70 + 40 * (float)k, 200 + 22 * (float)(k % 2)); put(710 - 40 * (float)k, 620 - 22 * (float)(k % 2)); } break;
        case 16: { static const int h[] = { 4, 7, 7, 3, 9, 9, 5, 5, 8, 8, 4, 6, 6 }; for (int c = 0; c < 13; ++c) { const float x = 54 + 56 * (float)c, top = 650 - 42 * (float)h[c]; bar(x, top, 0); for (int k = 0; k < h[c]; ++k) if ((k + c) % 2 || k > h[c] - 2) put(x, 650 - 42 * (float)k); } slide(200, 110, 5, 90, .7f); break; }
        case 17: round(210, 330, 100, 12, .8f); round(210, 330, 46, 5, .8f); round(520, 300, 84, 10, -.95f); round(520, 300, 34, 4, -.95f); round(390, 540, 100, 12, .8f); round(390, 540, 46, 5, .8f); line(60, 480, 210, 640, 6); line(720, 420, 580, 640, 7); line(680, 200, 740, 330, 4); line(40, 200, 80, 440, 4); break;
        case 18: for (int k = 0; k < 96; ++k) { const float t = Tau * (float)k / 96, r = 255 * std::fabs(std::cos(2.5f * t)); if (r > 50) put(M + r * 1.22f * std::cos(t - Tau / 4), 420 + r * .95f * std::sin(t - Tau / 4)); } put(M, 420); round(M, 420, 236, 30); for (int s = -1; s <= 1; s += 2) line(M + (float)s * 352, 190, M + (float)s * 352, 640, 8); break;
        default: line(120, 230, 660, 230, 11, true); line(120, 640, 660, 640, 11, true); line(84, 270, 84, 600, 7, true); line(696, 270, 696, 600, 7, true); pegs.erase(std::remove_if(pegs.begin(), pegs.end(), [](const Peg& p) { return (p.y < 240 && ((int)(p.x / 54) % 3 != 0)) || (p.y > 630 && std::fabs(p.x - 390) < 150) || (std::fabs(p.y - 430) < 40); }), pegs.end()); round(M, 435, 60, 7, 1.2f); round(M, 435, 118, 14, -.6f); round(M, 435, 172, 22); slide(180, 100, 5, 120, .8f); for (int s = -1; s <= 1; s += 2) { line(M + (float)s * 200, 300, M + (float)s * 250, 300, 2); line(M + (float)s * 180, 585, M + (float)s * 250, 560, 3); line(M + (float)s * 350, 380, M + (float)s * 350, 500, 3); } break;
        }
    }
};

} // namespace pz
