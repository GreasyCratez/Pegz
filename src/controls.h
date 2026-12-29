// controls.h - which pad, button or key does what. Everything the player can press is a number: MIDI channel (0-15) * 128 + note.
// SPDX-License-Identifier: MIT
#pragma once
#include "rules.h"
#include <map>
#include <string>

namespace pz {

constexpr uint32_t ActionColour[Actions] = { 0x18b8ff, 0x18b8ff, 0xffa818, 0x28d860, 0xff2860, 0xf0f0f0 };
inline const char* actionName(int a) { static const char* n[] = { "Left", "Right", "Up / middle", "Down / faster", "Shoot / OK", "Pause / back" }; return n[a]; }

struct Controls
{
    static constexpr int PadChannel = 9, KeyChannel = 15;
    std::map<int, int> to;                                   // what is pressed -> action
    std::array<int, 16> pads{ 37, 36, 42, 82, 40, 38, 46, 44, 48, 47, 45, 43, 49, 55, 51, 53 };      // notes of pads 1..16, the same on every MPC
    void force() { for (int i = 0; i < 16; ++i) pads[(size_t)i] = 54 + i / 4 * 8 + i % 4; }          // the lower left 4 x 4 of a Force

    int padCode(int pad) const { return PadChannel * 128 + pads[(size_t)pad]; }
    int padOf(int code) const { for (int i = 0; i < 16; ++i) if (padCode(i) == code) return i; return -1; }
    void preset(bool mirrored)                               // aim with one hand, shoot with the other
    {
        to.clear();
        static const int a[][2] = { {0, Left}, {2, Right}, {1, Down}, {5, Up}, {3, Shoot}, {7, Shoot}, {15, Pause} };
        static const int b[][2] = { {1, Left}, {3, Right}, {2, Down}, {6, Up}, {0, Shoot}, {4, Shoot}, {15, Pause} };
        for (auto& k : mirrored ? b : a) to[padCode(k[0])] = k[1];
    }
    int find(int code) const { const auto i = to.find(code); return i == to.end() ? -1 : i->second; }
    void assign(int code, int action) { to[code] = action; }
    void clear(int action) { for (auto i = to.begin(); i != to.end();) i = i->second == action ? to.erase(i) : std::next(i); }
    bool canUse(int code) const                              // not the touch sensors of the knobs and the strip: a hand resting there is not a press
    {
        const int ch = code / 128, n = code % 128;
        return !(ch == 0 && ((n >= 0x54 && n <= 0x63) || n == 0x4e));
    }
    std::string name(int code) const
    {
        const int p = padOf(code), n = code % 128; if (p >= 0) return "Pad " + std::to_string(p + 1);
        if (code / 128 == 0) return "Button " + std::to_string(n);
        static const char* k[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return "Key " + std::string(k[n % 12]) + std::to_string(n / 12 - 1);
    }
    std::string list(int action) const                       // "Pad 4, Pad 8"
    {
        std::string s; int n = 0;
        for (int p = 0; p < 16; ++p) if (find(padCode(p)) == action) { s += (n++ ? ", " : "Pad ") + std::to_string(p + 1); }
        for (auto& e : to) if (e.second == action && padOf(e.first) < 0) s += (n++ ? ", " : "") + name(e.first);
        return n ? s : "not set";
    }
};

} // namespace pz
