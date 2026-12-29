// pack.h - reads art.bin and sound.bin, made by tools/pack.py.
// SPDX-License-Identifier: MIT
#pragma once
#include "canvas.h"
#define STBI_NO_STDIO
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_image.h"
#pragma GCC diagnostic pop

namespace pz {

struct Sound { int channels = 1; std::vector<int16_t> d; int frames() const { return (int)d.size() / channels; } };

struct Pack
{
    std::map<std::string, Picture> pictures; std::map<std::string, Font> fonts; std::map<std::string, Sound> sounds;

    // "PZP1", then for each part: kind, 15 letters of name, 4 numbers, size, bytes
    bool load(const uint8_t* d, size_t n)
    {
        if (n < 8 || std::memcmp(d, "PZP1", 4)) return false;
        size_t at = 4;
        while (at < n)
        {
            if (n - at < 36) return false;
            const char kind = (char)d[at]; const std::string name(reinterpret_cast<const char*>(d + at + 1), ::strnlen(reinterpret_cast<const char*>(d + at + 1), 15));
            int v[4]; std::memcpy(v, d + at + 16, 16); uint32_t size; std::memcpy(&size, d + at + 32, 4); at += 36;
            if (size > n - at || !part(kind, name, v, d + at, size)) return false;
            at += size;
        }
        return true;
    }

private:
    bool part(char kind, const std::string& name, const int* v, const uint8_t* d, uint32_t size)
    {
        if (kind == 'P')
        {
            int w, h, c; uint8_t* p = stbi_load_from_memory(d, (int)size, &w, &h, &c, 4);
            if (!p) return false;
            Picture& o = pictures[name]; o.w = w; o.h = h; o.solid = c == 3; o.px.resize((size_t)(w * h));
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
            {
                const uint8_t* s = p + 4 * (y * w + x); const uint32_t a = s[3], k = a + (a >> 7);
                o.px[(size_t)((w - 1 - x) * h + y)] = a << 24 | (s[0] * k >> 8) << 16 | (s[1] * k >> 8) << 8 | (s[2] * k >> 8);
            }
            stbi_image_free(p);
            return true;
        }
        if (kind == 'F')
        {
            Font& f = fonts[name]; f.height = v[0]; size_t at = 0;
            for (auto& g : f.g)
            {
                if (at + 10 > size) return false;
                int16_t q[5]; std::memcpy(q, d + at, 10); at += 10; g.w = q[0]; g.h = q[1]; g.ox = q[2]; g.oy = q[3]; g.adv = q[4];
                const size_t m = (size_t)(g.w * g.h); if (g.w < 0 || g.h < 0 || at + m > size) return false;
                g.a.assign(d + at, d + at + m); at += m;
            }
            return true;
        }
        if (kind == 'S') return adpcm(sounds[name], v[0], v[1], d, size);
        return false;
    }
    static bool adpcm(Sound& s, int channels, int frames, const uint8_t* d, uint32_t size)       // IMA, 4 bits; one channel after the other
    {
        static const int step[] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
        static const int move[] = { -1, -1, -1, -1, 2, 4, 6, 8 };
        const size_t each = (size_t)(frames + 1) / 2;
        if (channels < 1 || channels > 2 || frames < 1 || each * (size_t)channels != size) return false;
        s.channels = channels; s.d.resize((size_t)(frames * channels));
        for (int c = 0; c < channels; ++c)
        {
            int v = 0, i = 0; const uint8_t* b = d + each * (size_t)c;
            for (int n = 0; n < frames; ++n)
            {
                const int q = b[n / 2] >> (n & 1) * 4 & 15, t = step[i]; int e = t >> 3;
                if (q & 1) e += t >> 2;
                if (q & 2) e += t >> 1;
                if (q & 4) e += t;
                v = std::max(-32768, std::min(32767, q & 8 ? v - e : v + e)); i = std::max(0, std::min(88, i + move[q & 7]));
                s.d[(size_t)(n * channels + c)] = (int16_t)v;
            }
        }
        return true;
    }
};

} // namespace pz
