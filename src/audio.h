// audio.h - the mixer: one tune and up to 16 effects, at 44100 Hz. render() allocates nothing and waits for nothing.
// SPDX-License-Identifier: MIT
#pragma once
#include "pack.h"
#include <atomic>

namespace pz {

class Mixer
{
public:
    std::atomic<float> music{.7f}, effects{.8f};
    void use(const Pack& p) { pack_ = &p; }
    // From the game. rate 1 = as recorded
    void play(const char* name, float gain = 1, float rate = 1, float pan = 0) { const auto i = pack_->sounds.find(name); if (i != pack_->sounds.end()) put({ &i->second, gain, rate, pan, false }); }
    void tune(const char* name, float rate = 1) { const auto i = pack_->sounds.find(name); put({ i == pack_->sounds.end() ? nullptr : &i->second, 1, rate, 0, true }); }

    void render(float* out, int n)                           // left, right, left, right
    {
        for (Order o; get(o);)
        {
            if (o.tune) { if (o.s != tune_.s && tune_.s) { old_ = tune_; oldGain_ = tuneGain_; } if (o.s != tune_.s) { tune_ = { o.s, 0, o.rate, 1, 1 }; tuneGain_ = 0; } tune_.rate = o.rate; continue; }
            Voice* v = &voices_[0]; for (Voice& x : voices_) { if (!x.s) { v = &x; break; } if (x.at > v->at) v = &x; }
            *v = { o.s, 0, o.rate, o.gain * std::min(1.f, 1 - o.pan), o.gain * std::min(1.f, 1 + o.pan) };
        }
        const float m = music.load(), e = effects.load();
        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0, el = 0, er = 0; musicNow_ += (m * duck_ - musicNow_) * .0006f; effectsNow_ += (e - effectsNow_) * .002f; duck_ += (1 - duck_) * .00003f;
            if (tune_.s) { tuneGain_ += (1 - tuneGain_) * .0002f; sample(tune_, true, tuneGain_, l, r); }
            if (old_.s) { oldGain_ *= .9997f; if (oldGain_ < .001f) old_.s = nullptr; else sample(old_, true, oldGain_, l, r); }
            for (Voice& v : voices_) if (v.s) sample(v, false, 1, el, er);
            out[2 * i] = soft(l * musicNow_ + el * effectsNow_); out[2 * i + 1] = soft(r * musicNow_ + er * effectsNow_);
        }
    }
    void duck() { put({ nullptr, 0, 0, 0, false }); }

private:
    struct Order { const Sound* s; float gain, rate, pan; bool tune; };
    struct Voice { const Sound* s = nullptr; double at = 0; float rate = 1, l = 1, r = 1; };
    static float soft(float x) { x = std::max(-1.5f, std::min(1.5f, x)); return .98f * (x - x * x * x * .1481f); }
    static void sample(Voice& v, bool loop, float g, float& l, float& r)
    {
        const int n = v.s->frames(), c = v.s->channels, i = (int)v.at, j = i + 1 < n ? i + 1 : loop ? 0 : i; const float f = (float)(v.at - i); const int16_t* d = v.s->d.data();
        const float a = ((float)d[i * c] * (1 - f) + (float)d[j * c] * f) * g / 32768.f, b = c > 1 ? ((float)d[i * c + 1] * (1 - f) + (float)d[j * c + 1] * f) * g / 32768.f : a;
        l += a * v.l; r += b * v.r; v.at += v.rate;
        if (v.at >= n) { if (loop) v.at -= n; else v.s = nullptr; }
    }
    bool get(Order& o) { const unsigned k = out_.load(std::memory_order_relaxed); if (k == in_.load(std::memory_order_acquire)) return false; o = ring_[k % 64]; out_.store(k + 1, std::memory_order_release); if (!o.tune && !o.s) { duck_ = .25f; return get(o); } return true; }
    void put(const Order& o) { const unsigned k = in_.load(std::memory_order_relaxed); if (k - out_.load(std::memory_order_acquire) >= 64) return; ring_[k % 64] = o; in_.store(k + 1, std::memory_order_release); }
    const Pack* pack_ = nullptr; std::array<Order, 64> ring_{}; std::atomic<unsigned> in_{0}, out_{0};
    std::array<Voice, 16> voices_{}; Voice tune_, old_; float tuneGain_ = 0, oldGain_ = 0, musicNow_ = 0, effectsNow_ = 0, duck_ = 1;
};

} // namespace pz
