// app.h - Pegz itself: the pages, the game on the screen, sparks, settings, results. Knows nothing about the MPC's hardware:
// main.cpp (MPC) and web.cpp (browser) feed it presses and touches and show what it drew.
// base_ holds what stands still (backdrop, cards, pegs). frame = base_ + what moves. Only squares that changed are put back and sent.
// SPDX-License-Identifier: MIT
#pragma once
#include "audio.h"
#include "controls.h"
#include "game.h"
#include <cstdio>
#include <memory>
#include <sstream>

namespace pz {

class App
{
public:
    Canvas frame; std::array<std::array<bool, TilesY>, TilesX> changed{};     // the picture, and which squares of it are new
    std::array<uint32_t, 16> lights{}; bool quit = false, saveNow = false, flip = false; int padLight = 3;
    Controls controls;

    App(const Pack& p, Mixer& m, uint32_t seed) : pack_(p), mix_(m), seed_(seed), chance_(seed ^ 0x5bd1e995u)
    {
        small_ = &p.fonts.at("small"); text_ = &p.fonts.at("text"); big_ = &p.fonts.at("big"); head_ = &p.fonts.at("head"); huge_ = &p.fonts.at("huge");
        sparks_.reserve(512); signs_.reserve(32); controls.preset(false); go(Title);
    }

    // --- in ---------------------------------------------------------------------------------------------------------
    void key(int code, bool down)
    {
        const int pad = controls.padOf(code); if (pad >= 0) padDown_[(size_t)pad] = down;
        if (down && learn_ >= 0) { if (controls.canUse(code)) learned(code); return; }
        const int a = controls.find(code);
        if (a < 0) return;
        if (page_ == Play) { held_[(size_t)a] = down; if (down) act(a); return; }
        if (!down) { if (menuHeld_ == a) menuHeld_ = -1; return; }
        menuHeld_ = a; menuWait_ = .38f; menu(a);
    }
    void knob(int channel, int number, int value)            // the Q-Links (16-31) and the wheel (100) send steps: 1, 2, ... to the right, 127, 126, ... to the left
    {
        if (channel || (number != 100 && (number < 16 || number > 31)) || !value) return;
        const int d = value < 64 ? value : value - 128;
        if (page_ == Play) { if (g_.state == Game::Aiming) { g_.turn((float)std::max(-12, std::min(12, d)) * .007f * (float)knobWay_); tick(); } return; }
        if (learn_ >= 0) return;
        if ((knobSum_ += d) >= 3 || knobSum_ <= -3 || number == 100) { const bool on = knobSum_ > 0; knobSum_ = 0; if (!buttons_.empty()) { const Button& b = buttons_[(size_t)focus_]; if (b.value && number != 100) change(b.id, on ? 1 : -1); else { focus_ = std::max(0, std::min((int)buttons_.size() - 1, focus_ + (on ? 1 : -1))); mix_.play("point"); } } }
    }
    enum { TouchDown, TouchMove, TouchUp };
    void touch(int what, int x, int y)
    {
        if (page_ != Play)
        {
            if (what != TouchDown) return;
            for (size_t i = 0; i < buttons_.size(); ++i)
            {
                const Button& b = buttons_[i];
                if (x < b.x - 4 || y < b.y - 4 || x >= b.x + b.w + 4 || y >= b.y + b.h + 4) continue;
                focus_ = (int)i;
                if (b.value) change(b.id, x < b.x + b.w * 3 / 4 ? -1 : 1, x < b.x + b.w / 2); else press(b.id);
                return;
            }
            return;
        }
        if (what == TouchUp) { if (finger_ == OnFire) held_[Shoot] = false; finger_ = None; return; }
        if (what == TouchDown)
        {
            if (x >= FireX - 14 && y >= FireY - 10) { finger_ = OnFire; held_[Shoot] = true; act(Shoot); return; }
            if (x >= 1040 && y < 118) { act(Pause); return; }
            finger_ = x > FieldX - 10 && x < FieldX + (int)FieldW + 10 ? OnField : None;
        }
        if (finger_ == OnField && g_.state == Game::Aiming) { g_.aimAt((float)(x - FieldX), (float)(y - FieldY)); tick(); }
    }

    // --- once a picture ---------------------------------------------------------------------------------------------
    void advance(float dt)
    {
        dt = std::max(0.f, std::min(.1f, dt)); now_ += dt;
        if (menuHeld_ >= 0 && menuHeld_ <= Down && page_ != Play && (menuWait_ -= dt) <= 0) { menuWait_ = .12f; menu(menuHeld_); }
        if (learn_ >= 0 && now_ > learnEnd_) { learn_ = -1; go(Keys, true); }
        if (page_ == Play) play(dt);
        for (auto& s : sparks_) { s.life -= dt; s.vy += 900 * dt * s.heavy; s.x += s.vx * dt; s.y += s.vy * dt; }
        sparks_.erase(std::remove_if(sparks_.begin(), sparks_.end(), [](const Spark& s) { return s.life <= 0; }), sparks_.end());
        for (auto& p : signs_) p.t += dt;
        signs_.erase(std::remove_if(signs_.begin(), signs_.end(), [](const Sign& s) { return s.t > s.last; }), signs_.end());
        for (auto& r : rings_) r.t += dt;
        rings_.erase(std::remove_if(rings_.begin(), rings_.end(), [](const Ring& r) { return r.t > .38f; }), rings_.end());
        kick_ *= std::exp(-dt * 12); wave_ += dt;
        if (page_ != Play && sparks_.size() < 26 && chance_.below(5) == 0) sparks_.push_back({ (float)chance_.below(ScreenW), 820, (float)(chance_.below(30) - 15), -(float)(24 + chance_.below(50)), 9, 9, 0, 1, KindColour[(size_t)chance_.below(4)] });
        draw(); shineOnPads();
    }

    std::string save() const
    {
        std::ostringstream o; o << "pegz 1\nquiet 1\nmusic " << music_ << "\neffects " << effects_ << "\nlights " << padLight << "\nturned " << flip << "\nknob " << knobWay_ << "\npower " << power_ << "\nreached " << reached_ << "\nbinds\n";
        for (auto& e : controls.to) o << "bind " << e.first << " " << e.second << "\n";
        for (int l = 0; l < Levels; ++l) if (best_[(size_t)l].score > 0) o << "best " << l << " " << best_[(size_t)l].score << " " << best_[(size_t)l].stars << "\n";
        return o.str();
    }
    void load(const std::string& s)
    {
        std::istringstream lines(s); std::string l; const auto in = [](long v, int lo, int hi) { return (int)std::max((long)lo, std::min((long)hi, v)); };
        if (!std::getline(lines, l) || l.compare(0, 6, "pegz 1")) return;
        bool quiet = false;                                   // saves from before the quieter start have no "quiet" line
        while (std::getline(lines, l))
        {
            std::istringstream w(l); std::string k; long a = 0, b = 0, c = 0; w >> k; const bool any = (bool)(w >> a); w >> b; w >> c;
            if (k == "quiet") quiet = true;
            if (k == "binds") controls.to.clear();
            if (!any) continue;
            if (k == "music") music_ = in(a, 0, 10); else if (k == "effects") effects_ = in(a, 0, 10); else if (k == "lights") padLight = in(a, 0, 4); else if (k == "turned") flip = a != 0;
            else if (k == "knob") knobWay_ = a < 0 ? -1 : 1; else if (k == "power") power_ = in(a, 0, Game::Specials - 1); else if (k == "reached") reached_ = in(a, 0, Levels - 1);
            else if (k == "bind" && a >= 0 && a < 2048 && b >= 0 && b < Actions) controls.to[(int)a] = (int)b;
            else if (k == "best" && a >= 0 && a < Levels && b > 0) best_[(size_t)a] = { b, in(c, 0, 3) };
        }
        level_ = reached_; if (!quiet) { music_ = std::min(music_, 3); effects_ = std::min(effects_, 3); }
        volumes(); go(Title);
    }
    // for the tests and the pictures
    void show(const std::string& page) { if (page == "title") go(Title); else if (page == "levels") go(Pick); else if (page == "settings") go(Settings); else if (page == "keys") go(Keys); else if (page == "leave") go(Leave); else if (page == "pause") act(Pause); else if (page == "learn") press(100 + Shoot); }
    void begin(int level, int power) { level_ = level; power_ = power; begin(); }
    void unlock(int n) { reached_ = n; }
    Game& game() { return g_; }
    bool playing() const { return page_ == Play; }
    std::string pageName() const { static const char* n[] = { "title", "levels", "play", "paused", "ended", "settings", "keys", "leave" }; return n[page_]; }

private:
    enum Page { Title, Pick, Play, Paused, Ended, Settings, Keys, Leave };
    enum Id { ToPlay = 1, ToSettings, ToLeave, Back, Resume, Again, ToPick, ToKeys, ToTitle, Next, Music, Effects, Lamps, Flip, KnobWay, LeaveNow, HandLeft, HandRight, ClearIt, Cancel };      // 100.. an action, 200.. a level, 300.. a power
    enum Finger { None, OnField, OnFire };
    struct Button { int x, y, w, h, id; std::string label, state; bool value = false; uint32_t colour = 0; };
    struct Spark { float x, y, vx, vy, life, all, heavy; int size; uint32_t colour; };
    struct Sign { std::string s; int x, y; uint32_t colour; int size; float t = 0, last = 1.3f; };       // size 0 small, 1 big, 2 huge
    struct Ring { float x, y, r, t; uint32_t colour; };
    struct Best { long score; int stars; };
    static constexpr uint32_t Ink = 0xf4f2fa, Soft = 0xb4b0c8, Card = 0x0c0a16, Gold = 0xffd84a;
    static constexpr uint32_t KindColour[4] = { 0x3c98ff, 0xff2c70, 0x40f050, 0xffc428 };
    static constexpr int FieldX = 250, FieldY = 14, FireX = 1070, FireY = 592;

    const Picture& pic(const char* n) const { return pack_.pictures.at(n); }
    void volumes() { mix_.music.store((float)(music_ * music_) / 100 * 1.5f); mix_.effects.store((float)(effects_ * effects_) / 100 * 1.4f); }
    static const char* powerName(int p) { static const char* n[] = { "Split", "Blast", "Long aim", "Fireball" }; return n[p]; }
    static const char* powerTells(int p) { static const char* n[] = { "A second ball", "Lights all pegs near it", "3 shots: see the bounce", "Next ball goes through" }; return n[p]; }

    // --- pages ------------------------------------------------------------------------------------------------------
    void go(Page p, bool stay = false)
    {
        const int keep = focus_; const Page was = page_; page_ = p; buttons_.clear(); repaint_ = true; learn_ = stay ? learn_ : -1; menuHeld_ = -1; held_.fill(false); finger_ = None; focus_ = 0;
        const auto add = [&](int x, int y, int w, int h, int id, const std::string& l, uint32_t c = 0) { buttons_.push_back({ x, y, w, h, id, l, "", false, c }); };
        const auto val = [&](int x, int y, int w, int h, int id, const std::string& l) { buttons_.push_back({ x, y, w, h, id, l, valueOf(id), true, 0 }); };
        switch (p)
        {
        case Title: add(390, 660, 500, 100, ToPlay, "PLAY"); add(60, 660, 300, 100, ToSettings, "Settings"); add(920, 660, 300, 100, ToLeave, "Back to the MPC"); mix_.tune("m.menu"); break;
        case Pick:
            for (int l = 0; l < Levels; ++l) add(60 + l % 5 * 154, 124 + l / 5 * 142, 142, 130, 200 + l, "");
            for (int k = 0; k < Game::Specials; ++k) add(850, 168 + k * 112, 370, 100, 300 + k, powerName(k));
            add(850, 700, 370, 72, Back, "Back"); focus_ = level_; mix_.tune("m.menu"); break;
        case Play: break;
        case Paused: add(420, 250, 440, 84, Resume, "Continue", 0x20a050); add(420, 350, 440, 84, Again, "Start again"); add(420, 450, 440, 84, ToSettings, "Settings"); add(420, 550, 440, 84, ToPick, "Levels"); break;
        case Ended: { const bool more = g_.state == Game::Finished && g_.level + 1 < Levels; if (more) { add(400, 560, 480, 88, Next, "Next level", 0x20a050); add(400, 664, 232, 80, Again, "Again"); add(648, 664, 232, 80, ToPick, "Levels"); } else { add(400, 560, 480, 88, Again, "Play again", 0xe8205c); add(400, 664, 480, 80, ToPick, "Levels"); } break; }
        case Settings:
            add(80, 160, 540, 96, ToKeys, "Controls", 0x2468c8); val(80, 274, 540, 96, Music, "Music"); val(80, 388, 540, 96, Effects, "Effects");
            val(660, 160, 540, 96, Lamps, "Pad lights"); val(660, 274, 540, 96, KnobWay, "Knob aims"); val(660, 388, 540, 96, Flip, "Turn picture"); add(80, 672, 240, 84, Back, "Back"); break;
        case Keys:
            for (int a = 0; a < Actions; ++a) add(600, 118 + a * 88, 600, 76, 100 + a, actionName(a));
            if (learn_ >= 0) { add(600, 706, 290, 70, ClearIt, "Clear"); add(910, 706, 290, 70, Cancel, "Cancel"); } else { add(80, 706, 190, 70, Back, "Back"); add(600, 706, 290, 70, HandLeft, "Aim: left hand"); add(910, 706, 290, 70, HandRight, "Aim: right hand"); }
            break;
        case Leave: add(420, 440, 440, 92, LeaveNow, "Back to the MPC", 0x2468c8); add(420, 550, 440, 92, ToTitle, "Stay"); focus_ = 1; break;
        }
        if (stay || (was == p && p != Play)) focus_ = std::min(keep, (int)buttons_.size() - 1);
        if (p != Play && was == Play) signs_.clear();
        if (p != was && p != Ended) { sparks_.clear(); rings_.clear(); }
    }
    std::string valueOf(int id) const
    {
        switch (id) { case Music: return music_ ? std::to_string(music_) : "Off"; case Effects: return effects_ ? std::to_string(effects_) : "Off"; case Flip: return flip ? "On" : "Off"; case Lamps: return padLight ? std::to_string(padLight) : "Off"; case KnobWay: return knobWay_ > 0 ? "Normal" : "Reversed"; }
        return "";
    }
    void change(int id, int d, bool label = false)
    {
        if (label) d = 1;                                    // a touch on the name goes on to the next one, and round
        const auto turn = [&](int& v, int lo, int hi) { v += d; if (v > hi) v = label ? lo : hi; if (v < lo) v = lo; };
        switch (id) { case Music: turn(music_, 0, 10); break; case Effects: turn(effects_, 0, 10); break; case Flip: flip = !flip; break; case Lamps: turn(padLight, 0, 4); break; case KnobWay: knobWay_ = -knobWay_; break; }
        volumes(); mix_.play("point"); saveNow = true; for (auto& b : buttons_) if (b.value) b.state = valueOf(b.id);
        repaint_ = true;
    }
    void press(int id)
    {
        if (id >= 300) { power_ = id - 300; saveNow = true; mix_.play("assign"); repaint_ = true; return; }
        if (id >= 200) { if (id - 200 > reached_) { mix_.play("wall"); return; } level_ = id - 200; mix_.play("ok"); begin(); return; }
        if (id >= 100) { learn_ = id - 100; focus_ = learn_; learnEnd_ = now_ + 10; mix_.play("ok"); go(Keys, true); return; }
        mix_.play(id == Back || id == ToTitle || id == ToPick || id == Cancel ? "back" : "ok");
        switch (id)
        {
        case ToPlay: case ToPick: fromPause_ = false; go(Pick); break; case ToSettings: fromPause_ = page_ == Paused; go(Settings); break; case ToLeave: go(Leave); break; case Back: back(); break;
        case Again: begin(); break; case Next: level_ = std::min(Levels - 1, g_.level + 1); begin(); break; case Resume: go(Play); tune(); break; case ToKeys: go(Keys); break; case ToTitle: go(Title); break; case LeaveNow: quit = true; break;
        case HandLeft: controls.preset(false); saveNow = true; go(Keys, true); break; case HandRight: controls.preset(true); saveNow = true; go(Keys, true); break;
        case ClearIt: controls.clear(learn_); saveNow = true; learn_ = -1; go(Keys, true); break; case Cancel: learn_ = -1; go(Keys, true); break;
        }
    }
    void back()
    {
        switch (page_) { case Pick: case Leave: go(Title); break; case Keys: go(Settings); break; case Settings: if (fromPause_) { fromPause_ = false; go(Paused); } else go(Title); break; case Paused: press(Resume); break; case Ended: go(Pick); break; default: go(Leave); }
    }
    void learned(int code)
    {
        controls.assign(code, learn_); mix_.play("assign"); saveNow = true; const int a = learn_; learn_ = -1; go(Keys, true); focus_ = a; burst(900, (float)(156 + a * 88), ActionColour[(size_t)a], 26, 260);
    }
    void menu(int a)
    {
        if (a == Pause) { mix_.play("back"); back(); return; }
        if (buttons_.empty()) return;
        const Button b = buttons_[(size_t)focus_];
        if (a == Shoot) { if (b.value) change(b.id, 1, true); else press(b.id); return; }
        if (b.value && (a == Left || a == Right)) { change(b.id, a == Left ? -1 : 1); return; }
        const int n = (int)buttons_.size(); int to = focus_;
        if (page_ == Settings) { if (a == Up) to = (focus_ + n - 1) % n; if (a == Down) to = (focus_ + 1) % n; }
        else
        {
            int nearest = 1 << 30; const int dx = a == Left ? -1 : a == Right ? 1 : 0, dy = a == Up ? -1 : a == Down ? 1 : 0, cx = b.x + b.w / 2, cy = b.y + b.h / 2;
            for (int i = 0; i < n; ++i)
            {
                const Button& o = buttons_[(size_t)i]; const int ox = o.x + o.w / 2 - cx, oy = o.y + o.h / 2 - cy, along = ox * dx + oy * dy, side = std::abs(ox * dy) + std::abs(oy * dx);
                if (i != focus_ && along > 20 && along + 2 * side < nearest) { nearest = along + 2 * side; to = i; }
            }
        }
        if (to != focus_) { focus_ = to; mix_.play("point"); }
    }

    // --- playing ----------------------------------------------------------------------------------------------------
    void tune() { mix_.tune(g_.party ? "m.party" : g_.level / 4 % 2 ? "m.day" : "m.night", 1); }
    void begin()
    {
        seed_ = seed_ * 1664525u + 1013904223u + (uint32_t)(now_ * 1000); g_.start(level_, power_, seed_ >> 4); sparks_.clear(); signs_.clear(); rings_.clear(); steps_ = 0; wait_ = 0; trailN_ = 0; tense_ = false; slow_ = 1; kick_ = 0; aimed_ = 0; go(Play); tune();
        signs_.push_back({ Board::name(level_), 640, 380, Ink, 1, 0, 2.2f }); signs_.push_back({ "LEVEL " + std::to_string(level_ + 1), 640, 300, Gold, 2, 0, 2.2f }); saveNow = true;
    }
    void act(int a)
    {
        if (a == Pause) { if (g_.state != Game::Finished && g_.state != Game::Failed) { mix_.play("back"); mix_.tune("none"); go(Paused); } return; }
        if (g_.state != Game::Aiming) return;
        if (a == Shoot) { g_.shoot(); shotAt_ = now_; }
        if (a == Up) g_.aim = 0;
        if (a == Left || a == Right) { g_.turn(a == Left ? -.008f : .008f); aimed_ = 0; tick(); }
    }
    void tick() { if (std::fabs(g_.aim - ticked_) > .05f) { ticked_ = g_.aim; mix_.play("aim"); } }
    void say(const std::string& s, float x, float y, uint32_t c, int size, float last = 1.3f) { const Font& f = size == 2 ? *head_ : size ? *big_ : *small_; const int w = Canvas::wide(f, s) / 2 + 8; if (signs_.size() < 30) signs_.push_back({ s, std::max(FieldX + w, std::min(FieldX + (int)FieldW - w, FieldX + (int)x)), std::max(40, FieldY + (int)y), c, size, 0, last }); }
    void burst(float x, float y, uint32_t c, int n, float v) { for (int i = 0; i < n && sparks_.size() < 380; ++i) { const float a = (float)chance_.below(6283) / 1000, q = v * (.25f + (float)chance_.below(100) / 130), l = .35f + (float)chance_.below(100) / 180; sparks_.push_back({ x, y, q * std::cos(a), q * std::sin(a) - v * .3f, l, l, 1, chance_.below(3) == 0 ? 1 : 0, c }); } }
    void play(float dt)
    {
        if (g_.state == Game::Finished || g_.state == Game::Failed) { if ((wait_ += dt) > 1.3f) go(Ended); return; }
        if (g_.state == Game::Aiming && (held_[Left] || held_[Right]) && held_[Left] != held_[Right]) { aimed_ += dt; if (aimed_ > .18f) { g_.turn((held_[Left] ? -1.f : 1.f) * dt * std::min(1.7f, .12f + (aimed_ - .18f) * 1.5f)); tick(); } }
        // slowly when the ball comes near the last target, and after it; quickly while the player holds Down or Shoot
        float want = 1; const Peg* last = g_.last(); bool close = false;
        if (g_.state == Game::Flying && last) for (auto& b : g_.balls) if (b.on) { const float dx = last->x - b.x, dy = last->y - b.y, d = std::hypot(dx, dy); if (d < 70 || (d < 150 && dx * b.vx + dy * b.vy > 0)) close = true; }
        if (close) { want = .22f; if (!tense_) { tense_ = true; mix_.play("tense"); mix_.duck(); } } else if (g_.party && g_.state == Game::Flying) want = now_ - lastAt_ < 1.4 ? .25f : .75f;
        else if (g_.state != Game::Aiming && (held_[Down] || (held_[Shoot] && now_ - shotAt_ > .4))) want = 2.6f;
        if (g_.state == Game::Aiming) tense_ = false;
        slow_ += (want - slow_) * std::min(1.f, dt * 14); steps_ += dt * Hz * slow_;
        while (steps_ >= 1) { steps_ -= 1; g_.step(); for (auto& e : g_.events) happened(e); g_.events.clear(); }
        if (g_.state == Game::Flying && g_.balls[0].on) { trail_[(size_t)(trailN_++ % Trail)] = { g_.balls[0].x, g_.balls[0].y }; } else trailN_ = 0;
        if (g_.party && g_.state == Game::Flying && chance_.below(4) == 0) burst((float)(FieldX + chance_.below((int)FieldW)), (float)(60 + chance_.below(420)), KindColour[chance_.below(4)], 22, 420);
    }
    static float note(int n) { static const int s[] = { 0, 2, 4, 7, 9 }; n = std::max(0, n - 1); if (n > 14) n = 10 + (n - 10) % 5; return std::pow(2.f, (float)(s[n % 5] + 12 * (n / 5)) / 12); }       // each hit is the next note of the scale
    void happened(const Event& e)
    {
        const float x = e.x + FieldX, y = e.y + FieldY, pan = std::max(-.7f, std::min(.7f, (e.x - FieldW / 2) / FieldW * 1.4f)); char t[48];
        switch (e.kind)
        {
        case Event::Shot: for (auto& q : signs_) q.last = std::min(q.last, q.t + .2f); mix_.play("shoot", 1, 1, 0); kick_ = 1; burst(x, y, 0xff80b0, 12, 240); hud_ = true; break;
        case Event::Hit:
        {
            const Peg& p = g_.pegs[(size_t)e.a]; mix_.play(p.brick ? "brick" : "peg", p.kind == Peg::Target ? 1.f : .8f, note(e.b), pan); burst(x, y, KindColour[p.kind], p.kind == Peg::Plain ? 4 : 9, 230); rings_.push_back({ x, y, 16, 0, KindColour[p.kind] }); if (!p.moves) dirty(e.a); hud_ = true; wave_ = 0; waveColour_ = KindColour[p.kind];
            if (p.kind == Peg::Bonus) { std::snprintf(t, sizeof t, "+%d", 500 * g_.times); say(t, e.x, e.y - 40, Gold, 1); }
            break;
        }
        case Event::Wall: mix_.play("wall", .8f, 1, pan); break; case Event::Rim: mix_.play("wall", 1, .8f, pan); break;
        case Event::Catch: mix_.play("catch", 1, 1, pan); say("BALL BACK!", e.x, 640, 0xffb060, 1); burst(x, y, 0xff9030, 30, 380); hud_ = true; break;
        case Event::Lost: mix_.play("gone", 1, 1, pan); break;
        case Event::Split: mix_.play("power", 1, 1, pan); say("SPLIT!", e.x, e.y - 60, 0x80ff90, 1); break;
        case Event::Blast: mix_.play("blast", 1, 1, pan); mix_.duck(); say("BLAST!", e.x, e.y - 60, 0x80ff90, 1); burst(x, y, 0xffb040, 60, 620); rings_.push_back({ x, y, 116, 0, 0xffc060 }); break;
        case Event::Aim: mix_.play("power", 1, 1, pan); say("LONG AIM", e.x, e.y - 60, 0x80ff90, 1); hud_ = true; break;
        case Event::Fire: mix_.play("power", 1, .8f, pan); say("FIREBALL NEXT", e.x, e.y - 60, 0xff9040, 1); hud_ = true; break;
        case Event::Times: mix_.play("times", 1, 1 + .06f * (float)std::min(e.a, 5)); std::snprintf(t, sizeof t, "SCORE x%d", e.a); say(t, FieldW / 2, 330, Gold, 2); hud_ = true; break;
        case Event::Free: mix_.play("free"); say("EXTRA BALL", FieldW / 2, 420, 0x80f0ff, 1, 1.8f); hud_ = true; break;
        case Event::Last: mix_.play("last"); mix_.tune("m.party"); lastAt_ = now_; say("ALL TARGETS!", FieldW / 2, 300, Gold, 2, 2.4f); burst(x, y, 0xffffff, 80, 700); base_.clip(FieldX, 688, (int)FieldW, 112); base_.draw(world(g_.level), 0, 0); base_.whole(); bins(); hud_ = true; break;
        case Event::Bin: mix_.play("bin", 1, .84f + .08f * (float)(e.a > 2 ? 4 - e.a : e.a)); say("+" + number(e.b), e.x, 620, Gold, 2, 2.f); burst(x, y, Gold, 60, 640); hud_ = true; break;
        case Event::Pop: { const Peg& p = g_.pegs[(size_t)e.a]; mix_.play("pop", .7f, std::min(3.f, 1 + .05f * (float)e.b), pan); burst(x, y, KindColour[p.kind], 3, 130); if (!p.moves) dirty(e.a); break; }
        case Event::Again: say("MISSED ALL: BALL BACK", FieldW / 2, 420, 0xffb060, 1, 1.8f); mix_.play("catch", .7f, .84f); hud_ = true; break;
        case Event::Turn: if (g_.lastHits > 2) { std::snprintf(t, sizeof t, "%d pegs", g_.lastHits); say(t, FieldW / 2, 366, Soft, 1, 1.5f); say("+" + number(g_.lastShot), FieldW / 2, 416, Ink, 2, 1.5f); } hud_ = true; for (size_t i = 0; i < g_.pegs.size(); ++i) if (!g_.pegs[i].gone && !g_.pegs[i].moves) dirty((int)i); break;      // the bonus peg is another one now
        case Event::Clear: end(true); break; case Event::Over: end(false); break; case Event::Stuck: break;
        }
    }
    void end(bool won)
    {
        wait_ = 0; Best& b = best_[(size_t)g_.level]; newBest_ = won && g_.score > b.score; newStars_ = won && g_.stars() > b.stars;
        if (won) { b.score = std::max(b.score, g_.score); b.stars = std::max(b.stars, g_.stars()); reached_ = std::max(reached_, std::min(Levels - 1, g_.level + 1)); mix_.play("star"); } else { mix_.tune("none"); mix_.play("over"); }
        saveNow = true; hud_ = true;
    }

    // --- drawing ----------------------------------------------------------------------------------------------------
    static std::string number(long v) { std::string s = std::to_string(v); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ","); return s; }
    const Picture& world(int l) const { static const char* n[] = { "world0", "world1", "world2", "world3", "world4" }; return pic(n[l / 4]); }
    bool onField() const { return page_ == Play || page_ == Paused || page_ == Ended; }
    const Picture& scene() const { return page_ == Title ? pic("title") : onField() ? world(g_.level) : pic("plain"); }

    void draw()
    {
        changed = {};
        if (repaint_) { paint(); repaint_ = hud_ = false; dirty_.clear(); } else if (page_ == Play) { for (int i : dirty_) patch(g_.pegs[(size_t)i]); dirty_.clear(); if (hud_) { hudCards(); hud_ = false; } }
        for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (frame.touched[(size_t)i][(size_t)j] || base_.touched[(size_t)i][(size_t)j]) { frame.copyTile(base_, i, j); changed[(size_t)i][(size_t)j] = true; }
        frame.touched = {}; base_.touched = {};
        if (page_ == Play) { frame.clip(FieldX, FieldY, (int)FieldW, ScreenH - FieldY); field(frame); frame.whole(); over(); } else overPage();
        for (auto& s : sparks_)
        {
            const Picture& g = pic(s.size ? "glow40" : "glow16"); const float k = std::min(1.f, s.life / s.all * 1.4f) * (page_ == Play || page_ == Ended ? 1.f : .5f * std::sin(std::min(1.f, s.life / s.all) * 3.14159f));
            frame.light(g, (int)s.x - g.w / 2, (int)s.y - g.h / 2, s.colour, k);
        }
        for (auto& s : signs_)
        {
            const float in = std::min(1.f, s.t * 9), out = std::min(1.f, (s.last - s.t) * 3), k = in * out; const Font& f = s.size == 2 ? *head_ : s.size ? *big_ : *small_; const int y = s.y - (int)(30 * s.t) + (int)((1 - in) * 26);
            frame.middle(f, s.x + 3, y + 4, 0, s.s, k * .75f); frame.middle(f, s.x, y, s.colour, s.s, k);
        }
        for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (frame.touched[(size_t)i][(size_t)j]) changed[(size_t)i][(size_t)j] = true;
    }

    // the field
    void dirty(int i) { dirty_.push_back(i); }
    void peg(Canvas& c, const Peg& p)
    {
        const int X = FieldX + (int)std::lround(p.x), Y = FieldY + (int)std::lround(p.y), row = p.lit ? 1 : 0;
        if (p.lit) c.light(pic("glow96"), X - 48, Y - 48, KindColour[p.kind], .55f); else if (p.kind) c.light(pic("glow96"), X - 48, Y - 48, KindColour[p.kind], .20f);
        if (p.brick) c.turned(pic("bricks"), p.kind * 64, row * 32, 64, 32, (float)FieldX + p.x, (float)FieldY + p.y, std::remainder(p.ang, 3.14159265f)); else c.draw(pic("pegs"), p.kind * 40, row * 40, 40, 40, X - 20, Y - 20);
    }
    void still(Canvas& c, float x, float y, float w, float h) { for (auto& p : g_.pegs) if (!p.gone && !p.moves && p.x > x - 50 && p.y > y - 50 && p.x < x + w + 50 && p.y < y + h + 50) peg(c, p); }
    void patch(const Peg& p)                                 // draws the place of one peg anew: backdrop, then every peg and glow that reaches into it
    {
        const int X = FieldX + (int)p.x - 50, Y = FieldY + (int)p.y - 50, x0 = std::max(X, FieldX), y0 = std::max(Y, FieldY); base_.clip(x0, y0, std::min(X + 100, FieldX + (int)FieldW) - x0, std::min(Y + 100, 688) - y0);      // 688: the bins start below
        base_.draw(world(g_.level), 0, 0); still(base_, p.x - 50, p.y - 50, 100, 100); base_.whole();
    }
    void bins()                                              // after the last target: five bins instead of the crate
    {
        static const uint32_t c[] = { 0x3c98ff, 0x40f050, 0xffc428, 0x40f050, 0x3c98ff };
        for (int i = 0; i < 5; ++i) { const int x = FieldX + i * 156; base_.shine(x + 4, 700, 148, 100, c[i], .16f); base_.shine(x + 4, 700, 148, 4, c[i], .8f); if (i) base_.shine(x - 2, 690, 4, 110, 0xffffff, .55f); base_.middle(i == 2 ? *big_ : *text_, x + 78, i == 2 ? 724 : 734, Ink, number(Game::binWorth(i))); }
    }
    void field(Canvas& c)                                    // what moves
    {
        for (auto& p : g_.pegs) if (p.moves && !p.gone) peg(c, p);
        if (g_.state == Game::Aiming && page_ == Play)
        {
            const auto way = g_.path(); const size_t n = way.size(); const float run = (float)std::fmod(now_ * 2.2, 1.0);
            for (size_t i = 0; i < n; ++i) { const float k = std::max(.25f, 1 - (float)i / 60), beat = .72f + .28f * std::sin(((float)i * .5f - run * Tau)); c.stamp(pic("dot"), 0, 10, FieldX + (int)way[i].x - 5, FieldY + (int)way[i].y - 5, g_.fireNext ? 0xffa040 : 0xffffff, (uint32_t)(256 * k * beat)); }
            if (n) c.light(pic("glow40"), FieldX + (int)way[n - 1].x - 20, FieldY + (int)way[n - 1].y - 20, 0xffffff, .5f);
        }
        if (const Peg* last = g_.last()) { const float k = .5f + .5f * (float)std::sin(now_ * 6); c.light(pic("glow240"), FieldX + (int)last->x - 120, FieldY + (int)last->y - 120, KindColour[1], .35f + .4f * k); }
        for (auto& r : rings_) { const float t = r.t / .38f, R = r.r + (r.r > 50 ? 30 : 26) * t; for (int k = 0, n = r.r > 50 ? 30 : 10; k < n; ++k) { const float a = Tau * (float)k / (float)n; c.light(pic("glow16"), (int)(r.x + R * std::cos(a)) - 8, (int)(r.y + R * std::sin(a)) - 8, r.colour, (1 - t) * .9f); } }
        // the balls: a tail of light, then the chrome
        const int m = std::min(trailN_, Trail); for (int i = 1; i < m; ++i) { const Dot& d = trail_[(size_t)((trailN_ - 1 - i) % Trail)]; const uint32_t col = g_.party ? KindColour[(i / 2 + (int)(now_ * 12)) % 4] : g_.balls[0].fire ? 0xff7020 : 0x70a8ff; c.light(pic(i < 5 ? "glow40" : "glow16"), FieldX + (int)d.x - (i < 5 ? 20 : 8), FieldY + (int)d.y - (i < 5 ? 20 : 8), col, .55f * (1 - (float)i / Trail)); }
        for (auto& b : g_.balls) if (b.on) ball(c, b);
        if (!g_.party) c.draw(pic("crate"), FieldX + (int)std::lround(g_.crateX) - 100, FieldY + (int)Game::CrateY - 24);
        // the cannon, with the next ball in its mouth
        const float s = std::sin(g_.aim), k = std::cos(g_.aim), back = 12 * kick_; if (g_.state == Game::Aiming && g_.ballsLeft > 0) { Ball b = g_.loaded(); b.fire = g_.fireNext; b.x -= s * 3; b.y -= k * 3; ball(c, b); }
        c.turned(pic("cannon"), 0, 0, 180, 180, (float)FieldX + Game::PivotX - s * back, (float)FieldY + Game::PivotY - k * back, -g_.aim);
    }
    void ball(Canvas& c, const Ball& b) { const int X = FieldX + (int)std::lround(b.x), Y = FieldY + (int)std::lround(b.y); c.light(pic(b.fire ? "glow96" : "glow40"), X - (b.fire ? 48 : 20), Y - (b.fire ? 48 : 20), b.fire ? 0xff7a20 : 0x88b0ff, b.fire ? 1.f : .5f); c.draw(pic("ball"), X - 13, Y - 13); if (b.fire) c.light(pic("glow40"), X - 20, Y - 20, 0xff5010, .8f); }
    void over()                                              // on top of the field: the big pad, the count of this shot
    {
        const bool ready = g_.state == Game::Aiming; if (ready != fireLit_ || held_[Shoot] != fireDown_) { fireLit_ = ready; fireDown_ = held_[Shoot]; hud_ = true; }
        if (ready) frame.light(pic("glow240"), FireX - 30, FireY - 30, 0xff2060, .22f + .18f * (float)std::sin(now_ * 4));
    }

    // the cards at the sides
    void card(int x, int y, int w, int h) { base_.draw(world(g_.level), x, y, w, h, x, y); }
    void fact(int x, int y, const char* name, const std::string& v) { card(x, y, 192, 112); base_.text(*small_, x + 22, y + 12, Soft, name); const Font& f = Canvas::wide(*big_, v) > 156 ? *text_ : *big_; base_.text(f, x + 21, y + 42 + (&f == text_ ? 8 : 0), Ink, v); }
    void hudCards()
    {
        const long now = g_.score + (g_.state == Game::Flying ? g_.shot : 0); fact(24, 110, "Score", number(now)); fact(24, 236, "Best", number(std::max(best_[(size_t)g_.level].score, now)));
        card(24, 362, 192, 414); base_.text(*small_, 46, 374, Soft, "Balls"); base_.right(*big_, 194, 366, g_.ballsLeft <= 2 ? 0xff6080 : Ink, std::to_string(g_.ballsLeft));
        for (int i = 0; i < std::min(15, g_.ballsLeft); ++i) base_.draw(pic("ballbig"), 48 + i % 3 * 51, 716 - i / 3 * 48 - (i % 3 == 1 ? 14 : 0));
        // targets, and what the score is multiplied with
        card(1064, 124, 192, 316); base_.draw(pic("pegsbig"), 72, 0, 72, 72, 1076, 132); base_.right(*big_, 1236, 142, Ink, std::to_string(g_.left)); base_.text(*small_, 1086, 204, Soft, g_.left == 1 ? "target left" : "targets left");
        static const int step[] = { 6, 11, 15, 18 }, worth[] = { 2, 3, 5, 10 }; const int hit = Game::Targets - g_.left;
        for (int i = 0; i < 18; ++i) { const int y = 416 - i * 10; base_.plate(1088, y, 40, 7, 3, i < hit ? (i < 6 ? 0xff2c70 : i < 11 ? 0xff5a50 : i < 15 ? 0xff9030 : 0xffd030) : 0x2a2636, i < hit ? 1.f : .9f, 0, 0, 1); }
        for (int i = 0; i < 4; ++i) { const int y = 416 - (step[i] - 1) * 10; const bool on = hit >= step[i]; base_.text(*(on && g_.times == worth[i] ? text_ : small_), 1146, y - (on && g_.times == worth[i] ? 17 : 12), on ? Gold : 0x8c86a0, "x" + std::to_string(worth[i])); }
        // the power
        card(1064, 454, 192, 116); const bool live = g_.fireNext || g_.longAim > 0; base_.stamp(pic("powers"), g_.special * 48, 48, 1082, 472, live ? Gold : KindColour[2]); base_.text(*small_, 1082, 530, live ? Gold : Soft, live && g_.longAim ? "Long aim: " + std::to_string(g_.longAim) : live ? "Fireball!" : powerName(g_.special)); int n = 0; for (auto& p : g_.pegs) n += p.kind == Peg::Power && !p.lit && !p.gone; base_.right(*big_, 1236, 466, n ? Ink : 0x6e6888, std::to_string(n));
        // the big pad
        base_.draw(world(g_.level), FireX - 6, FireY - 18, 210, 220, FireX - 6, FireY - 18); const bool ready = g_.state == Game::Aiming; base_.draw(pic(ready || held_[Shoot] ? "fire_on" : "fire"), FireX, FireY + (held_[Shoot] ? 3 : 0)); base_.middle(*text_, FireX + 90, FireY + 70, ready ? Ink : 0xd8a0b0, ready ? "SHOOT" : "FASTER");
    }

    void button(const Button& b)
    {
        if (page_ == Title) { const Font& f = b.id == ToPlay ? *head_ : *text_; base_.middle(f, b.x + b.w / 2, b.y + (b.h - f.height * 5 / 4) / 2, Ink, b.label); return; }
        if (b.id >= 200 && b.id < 300) { levelTile(b, b.id - 200); return; }
        const bool strong = b.colour != 0; base_.plate(b.x, b.y, b.w, b.h, 20, strong ? b.colour : Card, strong ? .95f : .88f, strong ? 0xffffff : 0x8c80b8, .35f, 2);
        if (strong) base_.shine(b.x + 14, b.y + 3, b.w - 28, 2, 0xffffff, .35f);
        if (b.id >= 300) { powerRow(b, b.id - 300); return; }
        if (b.id >= 100) { keyRow(b); return; }
        const Font& f = *text_; const int y = b.y + (b.h - f.height * 5 / 4) / 2;
        if (!b.value) { base_.middle(f, b.x + b.w / 2, y, Ink, b.label); return; }
        base_.text(f, b.x + 28, y, Soft, b.label); const int c = b.x + b.w * 3 / 4; base_.middle(f, c, y, Ink, b.state);
        const Picture& ic = pic("icons26"); base_.stamp(ic, 0, 26, b.x + b.w / 2 + 14, b.y + b.h / 2 - 13, Soft); base_.stamp(ic, 26, 26, b.x + b.w - 40, b.y + b.h / 2 - 13, Soft);
    }
    void levelTile(const Button& b, int l)                   // a small map of the board, its number, its stars
    {
        static const uint32_t tint[] = { 0x8a50ff, 0x18a8d0, 0xff7030, 0x20c890, 0x7860ff }; const bool open = l <= reached_; base_.plate(b.x, b.y, b.w, b.h, 18, open ? blend(0x0c0a16, tint[l / 4], .16f) & 0xffffff : Card, .92f, open ? tint[l / 4] : 0x4a4660, open ? .75f : .5f, 2);
        if (!maps_[(size_t)l]) maps_[(size_t)l] = std::make_unique<Board>(l);
        for (auto& p : maps_[(size_t)l]->pegs) { const int x = b.x + 12 + (int)(p.x * .151f), y = b.y + 8 + (int)((p.y - 150) * .165f); base_.box(x - 1, y - 1, p.brick ? 5 : 3, 3, open ? blend(tint[l / 4], 0xffffff, .35f) & 0xffffff : 0x5a5670, open ? .85f : .5f); }
        const std::string n = std::to_string(l + 1); if (open) { base_.text(*text_, b.x + 13, b.y + 91, 0, n, .8f); base_.text(*text_, b.x + 12, b.y + 89, Ink, n); for (int i = 0; i < 3; ++i) base_.stamp(pic("star"), 0, 26, b.x + 54 + i * 26, b.y + 96, i < best_[(size_t)l].stars ? Gold : 0x4c4662); }
        else base_.stamp(pic("star"), 26, 26, b.x + b.w - 38, b.y + 94, 0x8c86a0);
    }
    void powerRow(const Button& b, int p)
    {
        const bool on = p == power_; if (on) base_.plate(b.x, b.y, b.w, b.h, 20, 0x124a24, .95f, 0x60ff80, .9f, 3); base_.stamp(pic("powers"), p * 48, 48, b.x + 22, b.y + 26, on ? 0x80ff90 : Soft); base_.text(*text_, b.x + 90, b.y + 14, Ink, b.label); base_.text(*small_, b.x + 90, b.y + 54, on ? 0xc8f0d0 : Soft, powerTells(p));
    }
    void keyRow(const Button& b)
    {
        const int a = b.id - 100; const bool on = learn_ == a; base_.plate(b.x + 12, b.y + 12, 52, 52, 12, ActionColour[a], .9f, 0xffffff, .3f, 1); base_.stamp(pic("icons26"), a * 26, 26, b.x + 25, b.y + 25, 0x0c0a16);
        base_.text(*text_, b.x + 82, b.y + 19, Ink, b.label); std::string s = on ? "Hit a pad, button or key" : controls.list(a); while (!on && s.size() > 12 && Canvas::wide(*small_, s) > 280) { const size_t k = s.rfind(',', s.size() - 5); if (k == std::string::npos) break; s = s.substr(0, k) + ", ..."; }
        base_.right(*small_, b.x + b.w - 22, b.y + 23, on ? 0xffe060 : s == "not set" ? 0xff8090 : Soft, s);
    }
    void paint()
    {
        base_.whole(); base_.draw(scene(), 0, 0); if (page_ != Title) { if (onField()) base_.stamp(pic("mark"), 0, 100, 70, 38, Ink, 220); } else base_.stamp(pic("mark"), 0, 100, 24, 24, Ink, 230);
        if (onField())
        {
            hudCards(); base_.plate(1172, 22, 84, 84, 22, Card, .85f, 0x8c80b8, .5f, 2); base_.stamp(pic("icons"), 5 * 40, 40, 1194, 44, Ink);
            base_.clip(FieldX, FieldY, (int)FieldW, ScreenH - FieldY); if (g_.party) bins(); still(base_, 0, 0, FieldW, FieldH); if (page_ != Play) field(base_); base_.whole(); if (page_ != Play) base_.dim(.36f);
        }
        for (auto& r : base_.touched) r.fill(true);
        const auto head = [&](const std::string& t) { base_.text(*head_, 63, 39, 0, t, .6f); base_.text(*head_, 60, 36, Ink, t); };
        if (page_ == Pick) { int s = 0; for (auto& b : best_) s += b.stars; head("LEVELS"); base_.stamp(pic("star"), 0, 26, 700, 56, Gold); base_.text(*text_, 736, 48, Ink, std::to_string(s) + " / " + std::to_string(3 * Levels)); base_.text(*text_, 852, 64, Ink, "Power"); base_.text(*small_, 852, 108, Soft, "What the green pegs do"); base_.text(*small_, 62, 706, Soft, "Light all pink targets to win."); base_.text(*small_, 62, 738, Soft, "2 balls left: 2 stars. 5 balls left: 3 stars."); }
        if (page_ == Settings) { base_.text(*head_, 80, 44, Ink, "SETTINGS"); const Picture& m = pic("mark"); base_.stamp(m, 0, m.w, 1100, 700, Ink, 200); base_.text(*small_, 84, 520, Soft, "Aim with the pads, a Q-Link knob, the wheel, or a finger on the screen."); base_.text(*small_, 84, 554, Soft, "Hold Shoot or Down while the ball falls: it goes faster."); }
        if (page_ == Keys)
        {
            base_.text(*head_, 80, 44, Ink, "CONTROLS"); base_.right(*small_, 1200, 72, Soft, learn_ >= 0 ? "Waiting for a hit" : "Choose an action, then hit a pad"); base_.plate(80, 118, 490, 568, 26, Card, .82f, 0x8c80b8, .35f, 2);
            for (int p = 0; p < 16; ++p)
            {
                int x, y; padPlace(p, x, y); const int a = controls.find(controls.padCode(p)); base_.plate(x, y, 104, 104, 18, a < 0 ? 0x26222f : ActionColour[a], a < 0 ? .9f : .92f, 0xffffff, a < 0 ? .10f : .4f, 2, a < 0 ? 0 : .25f);
                if (a >= 0) base_.stamp(pic("icons"), a * 40, 40, x + 32, y + 26, 0x0c0a16);
                base_.text(*small_, x + 9, y + 72, a < 0 ? 0x8c86a0 : 0x0c0a16, std::to_string(p + 1));
            }
            base_.middle(*small_, 325, 634, Soft, "Your pads");
        }
        if (page_ == Leave) { base_.plate(360, 200, 560, 480, 30, Card, .9f, 0x8c80b8, .5f, 2); base_.middle(*big_, 640, 246, Ink, "Back to the MPC?"); base_.middle(*text_, 640, 330, Soft, "Pegz closes and the MPC starts."); base_.middle(*small_, 640, 376, Soft, "Your results are saved."); }
        if (page_ == Paused) { base_.plate(370, 120, 540, 550, 30, Card, .9f, 0x8c80b8, .5f, 2); base_.middle(*head_, 640, 160, Ink, "PAUSED"); }
        if (page_ == Ended)
        {
            const bool won = g_.state == Game::Finished; base_.plate(350, 60, 580, 706, 30, Card, .93f, won ? 0x60f0a0 : 0x8c80b8, .6f, 2); base_.middle(*head_, 640, 92, won ? 0x80ffb0 : Ink, won ? "LEVEL CLEAR" : "OUT OF BALLS");
            if (won) for (int i = 0; i < 3; ++i) base_.stamp(pic("starbig"), 0, 84, 490 + i * 108, 170 + (i == 1 ? 0 : 14), i < g_.stars() ? Gold : 0x38344c);
            else { base_.draw(pic("pegsbig"), 72, 0, 72, 72, 540, 184); base_.text(*big_, 626, 190, Ink, std::to_string(g_.left) + " left"); }
            base_.middle(*text_, 640, 284, Soft, "Score"); base_.middle(*huge_, 640, 312, Ink, number(g_.score));
            if (won) { base_.middle(*text_, 640, 424, Soft, std::to_string(g_.ballsLeft) + (g_.ballsLeft == 1 ? " ball left: +" : " balls left: +") + number(10000L * g_.ballsLeft)); if (g_.allGone()) base_.middle(*text_, 640, 462, 0x80f0ff, "Every peg gone: +100,000"); }
            else base_.middle(*text_, 640, 424, Soft, best_[(size_t)g_.level].score ? "Best " + number(best_[(size_t)g_.level].score) : "The crate gives balls back");
            if (newBest_) base_.middle(*big_, 640, 496, Gold, "New best!");
        }
        for (auto& b : buttons_) button(b);
    }
    static void padPlace(int p, int& x, int& y) { x = 98 + p % 4 * 116; y = 136 + (3 - p / 4) * 120; }
    void overPage()                                          // the light round what is chosen, and what moves on the pages
    {
        const float pulse = .55f + .45f * (float)std::sin(now_ * 5);
        if (!buttons_.empty()) { const Button& b = buttons_[(size_t)focus_]; const int g = page_ == Title ? 4 : 3; frame.plate(b.x - g, b.y - g, b.w + 2 * g, b.h + 2 * g, page_ == Title ? 30 : 22, 0, 0, learn_ >= 0 ? 0xffd040 : 0xffffff, .75f + .25f * pulse, 4, .45f + .4f * pulse); }
        if (page_ == Title) for (int k = 3; k < 8; ++k) { const float u = (float)(k - 7) / 7, t = u * (1.06f - .06f * u * u), on = std::max(0.f, (float)std::sin(now_ * 3 - k * .8)); static const int kind[] = { 0, 1, 0, 3, 0, 1, 2, 0 }; frame.light(pic("glow240"), (int)(600 + t * 520) - 120, (int)(590 - 190 * t * t) - 120, KindColour[kind[k % 8]], .10f + .35f * on); }
        if (page_ == Keys) for (int p = 0; p < 16; ++p) if (padDown_[(size_t)p]) { int x, y; padPlace(p, x, y); frame.plate(x, y, 104, 104, 18, 0xffffff, .55f, 0xffffff, 1, 3, .9f); }
        if (page_ == Ended && g_.state == Game::Finished && chance_.below(16) == 0) burst((float)(120 + chance_.below(1040)), (float)(100 + chance_.below(300)), KindColour[chance_.below(4)], 24, 420);
    }
    void shineOnPads()                                       // the pads show what they do; each hit sends a ring of its colour over them
    {
        for (int p = 0; p < 16; ++p)
        {
            const int a = controls.find(controls.padCode(p)); uint32_t c = a < 0 ? 0 : ActionColour[a]; c = padDown_[(size_t)p] ? 0xffffff : mul(c, 110);
            if (page_ == Play)
            {
                const float far = std::hypot((float)(p % 4) - 1.5f, (float)(p / 4) - 1.5f), w = 1 - std::fabs(wave_ * 9 - far) / 1.1f; if (w > 0) c = plus(mul(c, 100), mul(waveColour_, (uint32_t)(w * 256)));
                if (g_.party) c = KindColour[(int)(now_ * 12 + p % 4 + p / 4) % 4]; else if (g_.state == Game::Failed) c = (int)(wait_ * 9) % 2 ? 0xff1030 : 0x200004;
            }
            else if (page_ == Keys && learn_ >= 0) c = std::sin(now_ * 7) > 0 ? ActionColour[learn_] : 0x101010;
            lights[(size_t)p] = padLight ? mul(c, (uint32_t)(64 * padLight)) & 0xffffff : 0;
        }
    }

    static constexpr int Trail = 16;
    const Pack& pack_; Mixer& mix_; const Font *small_, *text_, *big_, *head_, *huge_; Canvas base_;
    Page page_ = Title; std::vector<Button> buttons_; int focus_ = 0, learn_ = -1, menuHeld_ = -1, knobSum_ = 0; float menuWait_ = 0; double learnEnd_ = 0, now_ = 0, shotAt_ = 0, lastAt_ = 0; bool repaint_ = true, hud_ = false, fromPause_ = false;
    std::array<bool, 16> padDown_{}; std::array<bool, Actions> held_{}; Finger finger_ = None;
    int music_ = 3, effects_ = 3, knobWay_ = 1, power_ = 0, level_ = 0, reached_ = 0; std::array<Best, Levels> best_{}; std::array<std::unique_ptr<Board>, Levels> maps_;
    Game g_; uint32_t seed_; Rng chance_; float steps_ = 0, wait_ = 0, slow_ = 1, kick_ = 0, aimed_ = 0, ticked_ = 0, wave_ = 9; uint32_t waveColour_ = 0; bool newBest_ = false, newStars_ = false, tense_ = false, fireLit_ = false, fireDown_ = false;
    std::array<Dot, Trail> trail_{}; int trailN_ = 0; std::vector<int> dirty_; std::vector<Spark> sparks_; std::vector<Sign> signs_; std::vector<Ring> rings_;
};

} // namespace pz
