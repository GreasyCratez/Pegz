// shots.cpp - the app without an MPC: a player that looks ahead plays it, every page becomes a picture (PPM), the drawing is timed.
//   shots <assets> <folder for pictures>
#include "../src/app.h"
#include <chrono>
#include <fstream>
#include <iterator>
using namespace pz;
static int fails = 0, checks = 0; static std::string dir;
static void check(bool ok, const std::string& what) { ++checks; if (!ok) { ++fails; std::printf("FAIL %s\n", what.c_str()); } }
static void shot(App& a, const std::string& n)
{
    std::ofstream f(dir + "/" + n + ".ppm", std::ios::binary); f << "P6\n1280 800\n255\n"; std::string s((size_t)1280 * 800 * 3, 0); size_t k = 0;
    for (int y = 0; y < 800; ++y) for (int x = 0; x < 1280; ++x) { const uint32_t c = *a.frame.at(x, y); s[k++] = (char)(c >> 16); s[k++] = (char)(c >> 8); s[k++] = (char)c; }
    f << s;
}
static double worst = 0, sum = 0; static long frames = 0, tiles = 0; static std::vector<float> wave, out(1470); static Mixer mix; static bool hear = true;
static std::vector<uint32_t> shown((size_t)(ScreenW * ScreenH));
static void one(App& a)
{
    const auto q = std::chrono::steady_clock::now(); a.advance(1 / 60.f); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - q).count(); if (a.playing()) { worst = std::max(worst, ms); sum += ms; ++frames; }
    for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (a.changed[(size_t)i][(size_t)j]) { if (a.playing()) ++tiles; for (int x = i * TileN; x < (i + 1) * TileN; ++x) std::copy_n(a.frame.at(x, j * TileN), TileN, &shown[(size_t)((ScreenW - 1 - x) * ScreenH + j * TileN)]); }
    mix.render(out.data(), 735); if (hear && wave.size() < 44100 * 2 * 60) wave.insert(wave.end(), out.begin(), out.end());
}
static void run(App& a, double sec) { for (int i = 0; i < sec * 60; ++i) one(a); }
static void tap(App& a, int act) { for (auto& e : a.controls.to) if (e.second == act) { a.key(e.first, true); one(a); a.key(e.first, false); one(a); return; } check(false, "no pad for an action"); }
static float clever(const Game& g, Rng& r)
{
    float best = -1, at = 0; for (int k = 0; k < 24; ++k) { Game q = g; q.aim = (float)(r.below(2400) - 1200) / 1000; const float a = q.aim; q.shoot(); for (int s = 0; s < Hz * 9 && q.state == Game::Flying; ++s) q.step(); const float w = (float)(q.hitTargets * 10 + q.hits + (q.ballsLeft - g.ballsLeft) * 8); if (w > best) { best = w; at = a; } }
    return at;
}
static void game(App& a, int level, int power, const std::string& n)
{
    a.begin(level, power); run(a, .5); shot(a, n + "-start"); run(a, 2.2); Rng r((uint32_t)level + 3); bool mid = false, near = false, party = false; int guard = 0;
    while (a.playing() && ++guard < 60 * 60 * 6)
    {
        Game& g = a.game(); if (g.state == Game::Aiming) { g.aim = clever(g, r); if (g.shots == 3) { run(a, .4); shot(a, n + "-aim"); } tap(a, Shoot); }
        one(a); if (!mid && g.shots > 2 && g.hits > 6) { mid = true; shot(a, n + "-mid"); } if (!near && g.left == 1 && g.state == Game::Flying) { near = true; run(a, .5); shot(a, n + "-one"); } if (!party && g.party) { party = true; run(a, .7); shot(a, n + "-party"); }
    }
    check(a.pageName() == "ended", n + " ends"); run(a, .5); shot(a, n + "-end"); check(shown == a.frame.px, "the squares that were sent make the whole picture");
}
int main(int n, char** v)
{
    if (n < 3) return 2;
    dir = v[2]; Pack pack; for (const char* f : { "/art.bin", "/sound.bin" }) { std::ifstream i(std::string(v[1]) + f, std::ios::binary); std::vector<uint8_t> d((std::istreambuf_iterator<char>(i)), {}); check(pack.load(d.data(), d.size()), f); }
    if (fails) return 1;
    for (const char* s : { "peg", "brick", "wall", "shoot", "aim", "catch", "free", "power", "blast", "pop", "gone", "tense", "last", "bin", "times", "star", "over", "point", "ok", "back", "assign", "m.night", "m.day", "m.menu", "m.party" }) check(pack.sounds.count(s), std::string("sound ") + s);
    mix.use(pack); auto a = std::make_unique<App>(pack, mix, 11); run(*a, 1); shot(*a, "1-title"); tap(*a, Shoot); check(a->pageName() == "levels", "Play opens the levels"); a->show("title"); a->show("settings"); run(*a, .3); shot(*a, "2-settings"); a->show("keys"); run(*a, .3); shot(*a, "2-keys"); a->show("learn"); a->key(9 * 128 + 49, true); a->key(9 * 128 + 49, false); check(a->controls.find(9 * 128 + 49) == Shoot, "a pad learned"); a->show("leave"); run(*a, .3); shot(*a, "2-leave");
    a->show("levels"); a->touch(App::TouchDown, 700, 600); check(!a->playing(), "a locked level stays shut"); a->touch(App::TouchDown, 100, 180); check(a->playing(), "level 1 opens"); run(*a, .2);
    // aiming: pad, knob, finger
    float was = a->game().aim; tap(*a, Right); check(a->game().aim > was, "a tap aims a little"); was = a->game().aim; a->knob(0, 16, 3); check(a->game().aim > was, "a knob to the right aims to the right"); a->knob(0, 100, 126); a->knob(5, 16, 9); tap(*a, Up); check(a->game().aim == 0, "Up aims at the middle");
    for (int x : { 300, 500, 640, 900 }) { a->touch(App::TouchDown, x, 480); a->touch(App::TouchUp, x, 480); Game g = a->game(); for (auto& p : g.pegs) p.gone = true; g.shoot(); float near = 999; for (int i = 0; i < Hz * 2 && g.balls[0].on; ++i) { g.step(); near = std::min(near, std::hypot(g.balls[0].x + 250 - (float)x, g.balls[0].y + 14 - 480)); } check(near < 16, "the ball flies through the finger's place, " + std::to_string(near)); }
    a->touch(App::TouchDown, 1150, 680); a->touch(App::TouchUp, 1150, 680); check(a->game().state == Game::Flying, "the big pad shoots"); run(*a, .3); a->show("pause"); run(*a, .2); shot(*a, "3-paused"); tap(*a, Shoot); check(a->playing(), "continue");
    for (int k = 0; k < 40 && a->pageName() != "ended"; ++k) { a->game().aim = 1.5f; a->game().ballsLeft = std::min(a->game().ballsLeft, 1); if (a->game().state == Game::Aiming && a->game().hits) a->game().ballsLeft = 0; tap(*a, Shoot); run(*a, 6); if (a->game().state == Game::Aiming && !a->game().ballsLeft) { a->game().ballsLeft = 1; } } if (a->pageName() == "ended") { shot(*a, "4-over"); }
    game(*a, 0, 0, "5-first"); check(a->save().find("reached 1") != std::string::npos || a->game().state == Game::Failed, "the next level opens"); hear = false;
    a->unlock(13); a->show("levels"); run(*a, .3); shot(*a, "4-levels"); a->unlock(19);
    game(*a, 5, 1, "6-diamonds"); game(*a, 9, 2, "7-turntable"); game(*a, 12, 3, "8-cassette"); game(*a, 19, 1, "9-last");
    const std::string s = a->save(); { App b(pack, mix, 1); b.load(s); check(b.save() == s, "saved and read back"); b.load("pegz 1\nmusic 99999\nbind 99999 77\nbind -4 1\nbest 99 1 1\npower 9\nreached 1000\nrubbish\n"); b.load("\xff\xfe junk"); }
    float peak = 0; for (float f : wave) peak = std::max(peak, std::fabs(f)); check(peak > .1f && peak <= 1.f, "sound level"); std::ofstream w(dir + "/play.raw", std::ios::binary); for (float f : wave) { const int16_t q = (int16_t)(f * 32000); w.write(reinterpret_cast<const char*>(&q), 2); }
    std::printf("%d checks, %d failed. A picture takes %.2f ms, at most %.2f; %.0f of 1000 squares new. Sound peak %.2f\n", checks, fails, sum / (double)frames, worst, (double)tiles / (double)frames, peak); return fails != 0;
}
