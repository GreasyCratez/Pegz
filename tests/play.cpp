// play.cpp - the rules without a screen: every board is checked, and a player that looks ahead plays them.   play [level]
#include "../src/game.h"
#include <cstdio>
#include <cstdlib>
using namespace pz;
static int fails = 0; static void check(bool ok, const char* what, int l) { if (!ok) { ++fails; std::printf("FAIL level %d: %s\n", l + 1, what); } }
int main(int n, char** v)
{
    const int from = n > 1 ? std::atoi(v[1]) - 1 : 0, to = n > 1 ? from + 1 : Levels, Games = 6;
    for (int l = from; l < to; ++l)
    {
        Game g; g.start(l, 0, 7); int moving = 0, bars = 0; float tight = 99; for (auto& p : g.pegs) { moving += p.moves != 0; bars += p.brick; }
        check((int)g.pegs.size() >= 40 && g.pegs.size() <= 130, "number of pegs", l);
        for (int k = 0; k < 400; ++k) { for (auto& p : g.pegs) p.place(k * .05); if (k && !moving) break; for (size_t a = 0; a < g.pegs.size(); ++a) { const Peg& p = g.pegs[a]; check(p.x > 14 && p.x < FieldW - 14 && p.y > 140 && p.y < 680, "a peg outside", l); for (size_t b = 0; b < a; ++b) tight = std::min(tight, space(p, g.pegs[b])); } if (fails > 20) return 1; }
        check(tight > 1, "pegs touch", l);
        int won = 0, stars[4] = {}, shots = 0, stuck = 0; long score = 0; double longest = 0; int reached = 0; std::vector<char> hit(g.pegs.size(), 0);
        for (int game = 0; game < Games; ++game)
        {
            g.start(l, game % Game::Specials, (uint32_t)(l * 100 + game + 1)); Rng r((uint32_t)game + 9); int guard = 0;
            while (g.state != Game::Finished && g.state != Game::Failed && ++guard < 80)
            {
                while (g.state == Game::Sweeping) g.step(); if (g.state != Game::Aiming) break;
                float best = -1, at = 0; for (int k = 0; k < 14; ++k) { Game q = g; q.aim = (float)(r.below(2400) - 1200) / 1000; const float a = q.aim; q.shoot(); for (int s = 0; s < Hz * 9 && q.state == Game::Flying; ++s) q.step(); const float w = (float)(q.hitTargets * 10 + q.hits + (q.ballsLeft - g.ballsLeft) * 8); if (w > best) { best = w; at = a; } }
                g.aim = at + (float)(r.below(60) - 30) / 1000;      // a hand is not that exact
                g.shoot(); double t = g.time; while (g.state == Game::Flying && g.time - t < 60) { g.step(); for (auto& e : g.events) { if (e.kind == Event::Hit) hit[(size_t)e.a] = 1; stuck += e.kind == Event::Stuck; } g.events.clear(); } longest = std::max(longest, g.time - t); check(g.state != Game::Flying, "a ball that never ends", l);
                int left = 0; for (auto& p : g.pegs) left += p.kind == Peg::Target && !p.lit && !p.gone; check(left == g.left, "count of targets", l);
            }
            for (int s = 0; s < Hz * 20 && g.state == Game::Sweeping; ++s) g.step();
            check(g.state == Game::Finished || g.state == Game::Failed, "the game ends", l); won += g.state == Game::Finished; ++stars[g.stars()]; score += g.score; shots += g.shots;
        }
        for (char c : hit) reached += c;
        std::printf("%2d %-15s %3d pegs %3d bricks %3d move, room %4.1f | won %d/%d  stars %d %d %d  score %7ld  %4.1f shots  longest %4.1f s  stuck %d  reached %d%%\n", l + 1, Board::name(l), (int)g.pegs.size(), bars, moving, tight, won, Games, stars[1], stars[2], stars[3], score / Games, (double)shots / Games, longest, stuck, (int)(100 * reached / (int)hit.size()));
    }
    return fails != 0;
}
