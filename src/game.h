// game.h - the rules: the ball, what it hits, the crate, the powers, the score. No drawing and no sound: it leaves a list of events.
// Shoot the ball in at the top and light all 20 targets with 10 balls. The crate that goes to and fro gives a ball back.
// SPDX-License-Identifier: MIT
#pragma once
#include "levels.h"

namespace pz {

struct Event { enum Kind { Shot, Hit, Wall, Rim, Catch, Lost, Split, Blast, Aim, Fire, Times, Free, Last, Bin, Pop, Stuck, Again, Turn, Clear, Over } kind; int a = 0, b = 0; float x = 0, y = 0; };

struct Ball { float x = 0, y = 0, vx = 0, vy = 0; bool on = false, fire = false; float ax = 0, ay = 0, still = 0; };
struct Dot { float x, y; };

class Game
{
public:
    enum State { Aiming, Flying, Sweeping, Finished, Failed };
    enum Special { SplitBall, BlastOff, LongAim, FireBall, Specials };
    static constexpr int Targets = 20, StartBalls = 10, BallsMax = 6;
    static constexpr float PivotX = FieldW / 2, PivotY = 34, Barrel = 74, Speed = 760, Gravity = 640, AimMost = 1.5f;
    static constexpr float CrateY = 712, CrateHalf = 80, CrateRim = 8;

    std::vector<Peg> pegs; std::array<Ball, BallsMax> balls{}; std::vector<Event> events;
    State state = Aiming; int level = 0, special = SplitBall, left = Targets, ballsLeft = StartBalls, times = 1, longAim = 0; long score = 0, shot = 0, lastShot = 0; int hits = 0, lastHits = 0, shots = 0, frees = 0;
    bool fireNext = false, party = false; float aim = 0, crateX = FieldW / 2; double time = 0; long base = 0; int hitTargets = 0;

    void start(int l, int power, uint32_t seed)
    {
        Rng keep(seed); *this = Game(); chance_ = keep; level = l; special = power; pegs = Board(l).pegs;
        // who is what: targets anywhere, the two powers not among the lowest pegs
        std::vector<int> order; for (int i = 0; i < (int)pegs.size(); ++i) order.push_back(i);
        for (int i = (int)order.size() - 1; i > 0; --i) std::swap(order[(size_t)i], order[(size_t)chance_.below(i + 1)]);
        for (int i = 0; i < Targets && i < (int)order.size(); ++i) pegs[(size_t)order[(size_t)i]].kind = Peg::Target;
        for (int i = Targets, n = 0; i < (int)order.size() && n < 2; ++i) if (Peg& p = pegs[(size_t)order[(size_t)i]]; p.y < 600) { p.kind = Peg::Power; ++n; }
        bonus();
    }

    void turn(float d) { aim = std::max(-AimMost, std::min(AimMost, aim + d)); }
    void aimAt(float x, float y)                             // so that the ball flies through this place
    {
        for (int i = 0; i < 4; ++i)
        {
            const float dx = x - (PivotX + Barrel * std::sin(aim)), dy = y - (PivotY + Barrel * std::cos(aim)), A = Gravity * Gravity / 4, B = Speed * Speed + Gravity * dy, q = B * B - 4 * A * (dx * dx + dy * dy);
            const float t = std::sqrt(std::max(1e-6f, (B - std::sqrt(std::max(0.f, q))) / (2 * A))); aim = std::max(-AimMost, std::min(AimMost, std::atan2(dx, dy - Gravity / 2 * t * t)));
        }
    }
    bool shoot()
    {
        if (state != Aiming || ballsLeft < 1) return false;
        --ballsLeft; ++shots; Ball b = loaded(); b.fire = fireNext; fireNext = false; if (longAim > 0) --longAim; balls.fill({}); balls[0] = b; state = Flying; base = 0; hits = hitTargets = 0; shot = 0; sweep_ = 0; tell(Event::Shot, 0, 0, b.x, b.y); return true;
    }
    Ball loaded() const { Ball b; const float s = std::sin(aim), c = std::cos(aim); b.x = PivotX + Barrel * s; b.y = PivotY + Barrel * c; b.vx = Speed * s; b.vy = Speed * c; b.on = true; b.ax = b.x; b.ay = b.y; return b; }

    void step()
    {
        const float dt = 1.f / Hz; time += dt; for (auto& p : pegs) if (p.moves && !p.gone) p.place(time);
        crateX = FieldW / 2 + (FieldW / 2 - CrateHalf - 12) * std::sin((float)time * .95f);
        if (state == Flying)
        {
            bool any = false; for (auto& b : balls) if (b.on) { move(b, dt); any |= b.on; }
            if (!any) endShot();
        }
        else if (state == Sweeping && (sweep_ -= dt) <= 0)
        {
            for (size_t i = 0; i < pegs.size(); ++i) if (pegs[i].lit && !pegs[i].gone) { pegs[i].gone = true; tell(Event::Pop, (int)i, ++popped_, pegs[i].x, pegs[i].y); sweep_ = std::max(.016f, .06f - .0015f * (float)popped_); return; }
            if (sweep_ < -.35f) next();
        }
    }

    std::vector<Dot> path() const                            // where the ball will go: to the first peg, or to the second with Long aim
    {
        std::vector<Dot> o; Ball b = loaded(); int bounces = longAim > 0 && !fireNext ? 1 : 0; float run = 0;
        for (int i = 0; i < Hz * 3 && o.size() < 90; ++i)
        {
            const float x = b.x, y = b.y; fall(b, 1.f / Hz); walls(b); run += std::hypot(b.x - x, b.y - y); if (b.y > CrateY) break;
            if (run > 19) { run -= 19; o.push_back({ b.x, b.y }); }
            for (auto& p : pegs) { if (p.gone || std::fabs(p.y - b.y) > 42) continue; float nx, ny; const float d = distance(p, b.x, b.y, nx, ny), r = BallR + (p.brick ? BrickR : PegR); if (d < r) { if (!bounces--) { o.push_back({ b.x, b.y }); return o; } bounce(b, p, nx, ny, d, r); } }
        }
        return o;
    }
    const Peg* last() const { if (left != 1) return nullptr; for (auto& p : pegs) if (p.kind == Peg::Target && !p.lit && !p.gone) return &p; return nullptr; }
    bool allGone() const { for (auto& p : pegs) if (!p.lit && !p.gone) return false; return true; }
    static int timesFor(int hit) { return hit >= 18 ? 10 : hit >= 15 ? 5 : hit >= 11 ? 3 : hit >= 6 ? 2 : 1; }
    static int bin(float x) { return std::max(0, std::min(4, (int)(x / (FieldW / 5)))); }
    static int binWorth(int b) { static const int w[] = { 10000, 50000, 100000, 50000, 10000 }; return w[b]; }
    static long freeAt(int n) { static const long f[] = { 15000, 50000, 120000 }; return n < 3 ? f[n] : 2000000000L; }
    int stars() const { return state != Finished ? 0 : ballsLeft >= 5 ? 3 : ballsLeft >= 2 ? 2 : 1; }

private:
    void tell(Event::Kind k, int a = 0, int b = 0, float x = 0, float y = 0) { events.push_back({ k, a, b, x, y }); }
    static void fall(Ball& b, float dt) { b.vy += Gravity * dt; b.x += b.vx * dt; b.y += b.vy * dt; const float v = std::hypot(b.vx, b.vy); if (v > 1500) { b.vx *= 1500 / v; b.vy *= 1500 / v; } }
    static bool walls(Ball& b)
    {
        bool hit = false;
        if (b.x < BallR) { b.x = BallR; hit = b.vx < -60; b.vx = std::fabs(b.vx) * .86f; } if (b.x > FieldW - BallR) { b.x = FieldW - BallR; hit = b.vx > 60; b.vx = -std::fabs(b.vx) * .86f; }
        if (b.y < BallR) { b.y = BallR; hit = b.vy < -60; b.vy = std::fabs(b.vy) * .86f; }
        return hit;
    }
    static void bounce(Ball& b, const Peg& p, float nx, float ny, float d, float r)
    {
        if (d < 1e-3f) { nx = 0; ny = -1; d = 1; }
        nx /= d; ny /= d; b.x += nx * (r - d); b.y += ny * (r - d); const float v = (b.vx - p.vx) * nx + (b.vy - p.vy) * ny;
        if (v < 0) { b.vx -= 1.80f * v * nx; b.vy -= 1.80f * v * ny; }
    }
    void move(Ball& b, float dt)
    {
        fall(b, dt); if (walls(b)) tell(Event::Wall, 0, 0, b.x, b.y);
        for (size_t i = 0; i < pegs.size(); ++i)
        {
            Peg& p = pegs[i]; if (p.gone || std::fabs(p.y - b.y) > 42 || std::fabs(p.x - b.x) > 42) continue;
            float nx, ny; const float d = distance(p, b.x, b.y, nx, ny), r = BallR + (p.brick ? BrickR : PegR); if (d >= r) continue;
            if (!b.fire) bounce(b, p, nx, ny, d, r);
            if (!p.lit) light(i, &b);
        }
        if (!party)
        {
            for (int s = -1; s <= 1; s += 2) { const float nx = b.x - crateX - (float)s * CrateHalf, ny = b.y - CrateY, d = std::hypot(nx, ny), r = BallR + CrateRim; if (d < r && d > 0) { const float v = (b.vx * nx + b.vy * ny) / d; b.x += nx / d * (r - d); b.y += ny / d * (r - d); if (v < 0) { b.vx -= 1.7f * v * nx / d; b.vy -= 1.7f * v * ny / d; tell(Event::Rim, 0, 0, b.x, b.y); } } }
            if (b.y > CrateY + 4 && b.vy > 0 && std::fabs(b.x - crateX) < CrateHalf - 4) { b.on = false; ++ballsLeft; tell(Event::Catch, 0, 0, b.x, b.y); return; }
        }
        if (b.y > FieldH + BallR) { b.on = false; if (party) { const int k = bin(b.x); score += binWorth(k); tell(Event::Bin, k, binWorth(k), b.x, FieldH - 60); } else tell(Event::Lost, 0, 0, b.x, b.y); return; }
        // a ball that lies still or trembles on lit pegs: they give way
        if (std::hypot(b.x - b.ax, b.y - b.ay) > 46) { b.ax = b.x; b.ay = b.y; b.still = 0; }
        else if ((b.still += dt) > 1.1f)
        {
            b.still = .7f; int gone = 0; for (size_t i = 0; i < pegs.size(); ++i) { Peg& p = pegs[i]; if (p.lit && !p.gone && std::hypot(p.x - b.x, p.y - b.y) < 62) { p.gone = true; ++gone; tell(Event::Pop, (int)i, ++popped_, p.x, p.y); } }
            if (!gone) { b.vx += (float)(chance_.below(400) - 200); b.vy -= 260; } tell(Event::Stuck, gone);
        }
    }
    void light(size_t i, Ball* by)
    {
        Peg& p = pegs[i]; p.lit = true; ++hits; static const int worth[] = { 10, 100, 10, 500 }; base += worth[p.kind] * times; shot = base * hits; tell(Event::Hit, (int)i, hits, p.x, p.y);
        while (shot >= freeAt(freeShot_)) { ++freeShot_; ++ballsLeft; ++frees; tell(Event::Free, freeShot_); }
        if (p.kind == Peg::Target)
        {
            --left; ++hitTargets; const int t = timesFor(Targets - left); if (t != times) { times = t; tell(Event::Times, t); }
            if (left == 0) { party = true; tell(Event::Last, 0, 0, p.x, p.y); }
        }
        if (p.kind == Peg::Power) power(i, by);
    }
    void power(size_t i, Ball* by)
    {
        const float x = pegs[i].x, y = pegs[i].y;
        switch (special)
        {
        case SplitBall: for (auto& b : balls) if (!b.on) { b = {}; b.on = true; b.x = x; b.y = y - PegR - BallR - 1; b.vx = by && by->vx > 0 ? -260.f : 260.f; b.vy = -330; b.ax = b.x; b.ay = b.y; tell(Event::Split, 0, 0, x, y); break; } break;
        case BlastOff: tell(Event::Blast, 0, 0, x, y); for (size_t k = 0; k < pegs.size(); ++k) if (!pegs[k].lit && !pegs[k].gone && std::hypot(pegs[k].x - x, pegs[k].y - y) < 116) light(k, by); break;
        case LongAim: longAim += 3; tell(Event::Aim, longAim, 0, x, y); break;
        case FireBall: fireNext = true; tell(Event::Fire, 0, 0, x, y); break;
        }
    }
    void bonus() { std::vector<size_t> free; for (size_t i = 0; i < pegs.size(); ++i) { Peg& p = pegs[i]; if (p.gone || p.lit) continue; if (p.kind == Peg::Bonus) p.kind = Peg::Plain; if (p.kind == Peg::Plain) free.push_back(i); } if (!free.empty()) pegs[free[(size_t)chance_.below((int)free.size())]].kind = Peg::Bonus; }
    void endShot()
    {
        state = Sweeping; sweep_ = .12f; popped_ = 0; lastShot = shot; lastHits = hits; score += shot; freeShot_ = 0;
        if (!hits) { ++ballsLeft; tell(Event::Again); }      // hit nothing at all: the ball comes back
    }
    void next()
    {
        if (left == 0) { score += 10000L * ballsLeft + (allGone() ? 100000 : 0); state = Finished; tell(Event::Clear); }
        else if (ballsLeft < 1) { state = Failed; tell(Event::Over); }
        else { state = Aiming; bonus(); tell(Event::Turn); }
    }
    Rng chance_; float sweep_ = 0; int popped_ = 0, freeShot_ = 0;
};

} // namespace pz
