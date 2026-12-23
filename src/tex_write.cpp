#include "tex_write.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <thread>
#define STB_DXT_IMPLEMENTATION
#include "../stb/stb_dxt.h"
#include "../third/bc7enc.h"
static bool bc(u32 f) { return f >= 64; } static u32 blockSize(u32 f) { return f == 64 || f == 67 ? 8 : 16; } static bool oneChannel(u32 f) { return f == 16 || f == 17; }
bool canEncode(u32 f) { return f == 0 || f == 10 || f == 16 || f == 17 || f == 64 || f == 66 || f == 67 || f == 68 || f == 71; }
bool hasAlphaChannel(u32 f) { return f == 0 || f == 10 || f == 16 || f == 65 || f == 66 || f == 71; }
u32 fullMips(u32 w, u32 h, u32 f) { u32 n = 1; if (bc(f)) while ((w >> n) >= 4 && (h >> n) >= 4) n++; else while ((w >> n) || (h >> n)) n++; return n; } // block formats stop at 4 x 4, like the game's own files
size_t mipBytes(u32 w, u32 h, u32 f, u32* pitch) { w = std::max(1u, w); h = std::max(1u, h); u32 p = bc(f) ? (w + 3) / 4 * blockSize(f) : oneChannel(f) ? (w + 3) & ~3u : w * 4; if (pitch) *pitch = p; return (size_t)p * (bc(f) ? (h + 3) / 4 : h); }
static void parallel(int n, const std::function<void(int)>& f) { int k = std::max(1, std::min(16, (int)std::thread::hardware_concurrency())); if (n < 8 || k == 1) { for (int i = 0; i < n; i++) f(i); return; } std::vector<std::thread> t; for (int a = 0; a < k; a++) t.emplace_back([=, &f] { for (int i = a; i < n; i += k) f(i); }); for (auto& x : t) x.join(); }

static const float* toLinear() { static float T[256]; static bool ok = [] { for (int i = 0; i < 256; i++) { float c = i / 255.f; T[i] = c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); } return true; }(); (void)ok; return T; }
static u8 fromLinear(float c) { c = c <= .0031308f ? c * 12.92f : 1.055f * powf(c, 1 / 2.4f) - .055f; return (u8)lrintf(std::min(1.f, std::max(0.f, c)) * 255); }
Image resize(const Image& a, int w, int h, bool srgb) { // area filter when shrinking, linear when growing
    if (w == a.w && h == a.h) return a; const float* L = toLinear(); struct Tap { int i; float w; }; auto taps = [](int from, int to) { std::vector<std::vector<Tap>> r(to); double s = (double)from / to, rad = std::max(1., s); for (int o = 0; o < to; o++) { double c = (o + .5) * s, sum = 0; std::vector<std::pair<int, double>> t; if (s >= 1) { double a = o * s, b = a + s; for (int i = (int)a; i < from && i < b - 1e-9; i++) t.push_back({ i, std::min(b, i + 1.) - std::max(a, (double)i) }); } else for (int i = (int)floor(c - rad); i <= (int)ceil(c + rad); i++) { double k = 1 - fabs(i + .5 - c) / rad; if (k > 0) t.push_back({ std::min(from - 1, std::max(0, i)), k }); } for (auto& x : t) sum += x.second; for (auto& x : t) r[o].push_back({ x.first, (float)(x.second / sum) }); } return r; };
    auto tx = taps(a.w, w), ty = taps(a.h, h); std::vector<float> m((size_t)w * a.h * 4); parallel(a.h, [&](int y) { for (int x = 0; x < w; x++) { float s[4] = {}; for (auto& t : tx[x]) { const u8* p = &a.px[((size_t)y * a.w + t.i) * 4]; for (int k = 0; k < 4; k++) s[k] += t.w * (srgb && k < 3 ? L[p[k]] : p[k] / 255.f); } memcpy(&m[((size_t)y * w + x) * 4], s, 16); } });
    Image o; o.w = w; o.h = h; o.px.resize((size_t)w * h * 4); parallel(h, [&](int y) { for (int x = 0; x < w; x++) { float s[4] = {}; for (auto& t : ty[y]) { const float* p = &m[((size_t)t.i * w + x) * 4]; for (int k = 0; k < 4; k++) s[k] += t.w * p[k]; } u8* q = &o.px[((size_t)y * w + x) * 4]; for (int k = 0; k < 4; k++) q[k] = srgb && k < 3 ? fromLinear(s[k]) : (u8)lrintf(std::min(1.f, std::max(0.f, s[k])) * 255); } }); return o;
}
static Bytes encode(const Image& im, u32 f) {
    u32 pitch; Bytes out(mipBytes(im.w, im.h, f, &pitch), 0); if (!bc(f)) { for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) { const u8* p = &im.px[((size_t)y * im.w + x) * 4]; if (oneChannel(f)) out[(size_t)y * pitch + x] = p[f == 16 ? 3 : 0]; else { u8* q = &out[(size_t)y * pitch + x * 4]; memcpy(q, p, 4); if (f == 0) std::swap(q[0], q[2]); } } return out; }
    static bool once = (bc7enc_compress_block_init(), true); (void)once; bc7enc_compress_block_params bp; bc7enc_compress_block_params_init(&bp); bc7enc_compress_block_params_init_linear_weights(&bp); u32 bs = blockSize(f); int bw = (im.w + 3) / 4, bh = (im.h + 3) / 4;
    parallel(bh, [&](int by) { for (int bx = 0; bx < bw; bx++) { u8 b[64]; for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) memcpy(b + (y * 4 + x) * 4, &im.px[((size_t)std::min(im.h - 1, by * 4 + y) * im.w + std::min(im.w - 1, bx * 4 + x)) * 4], 4); u8* d = &out[((size_t)by * bw + bx) * bs];
            if (f == 71) bc7enc_compress_block(d, b, &bp); else if (f == 64 || f == 66) { if (f == 64) for (int i = 0; i < 16; i++) b[i * 4 + 3] = 255; stb_compress_dxt_block(d, b, f == 66, STB_DXT_HIGHQUAL); } else { u8 c[32]; int n = f == 67 ? 1 : 2; for (int i = 0; i < 16; i++) for (int k = 0; k < n; k++) c[i * n + k] = b[i * 4 + k]; if (n == 1) stb_compress_bc4_block(d, c); else stb_compress_bc5_block(d, c); } } }); return out;
}
std::vector<Bytes> encodeMips(const EncodeJob& j) {
    if (!canEncode(j.fmt)) throw ParseError("Textures cannot be written in this format."); std::vector<Bytes> r; Image cur = j.img;
    for (u32 m = 0; m < j.mips; m++) { u32 w = std::max(1, j.img.w >> m), h = std::max(1, j.img.h >> m); const Texture::Region* g = nullptr; if (j.raw) for (auto& q : j.raw->regions) if (q.mip == m && !q.face && j.raw->w == (u32)j.img.w && j.raw->h == (u32)j.img.h && j.raw->format == j.fmt) g = &q; if (m) { cur = resize(cur, w, h, j.srgb && !j.normal); if (j.normal) for (size_t i = 0; i < cur.px.size(); i += 4) { float v[3], l = 0; for (int k = 0; k < 3; k++) { v[k] = cur.px[i + k] / 127.5f - 1; l += v[k] * v[k]; } l = sqrtf(l); if (l > .1f) for (int k = 0; k < 3; k++) cur.px[i + k] = (u8)lrintf(std::min(1.f, std::max(-1.f, v[k] / l)) * 127.5f + 127.5f); } }
        if (g) { u32 pitch; size_t need = mipBytes(w, h, j.fmt, &pitch), tight = bc(j.fmt) ? need : (size_t)w * h * (oneChannel(j.fmt) ? 1 : 4); if (g->size == need) { r.emplace_back(j.raw->file.begin() + g->off, j.raw->file.begin() + g->off + need); continue; } if (g->size == tight) { Bytes b(need, 0); u32 row = (u32)(tight / h); for (u32 y = 0; y < h; y++) memcpy(&b[(size_t)y * pitch], &j.raw->file[g->off + (size_t)y * row], row); r.push_back(b); continue; } } r.push_back(encode(cur, j.fmt)); }
    return r;
}
static bool swizzled(const Texture& t) { auto* z = t.swizzle; return !(z[0] == 0 && z[1] == 1 && z[2] == 2 && z[3] == 3) && std::max({ z[0], z[1], z[2], z[3] }) < 6; }
void toStored(Image& im, const Texture& t, u32 fmt) {
    bool opaque = true; for (size_t i = 3; i < im.px.size() && opaque; i += 4) opaque = im.px[i] == 255; bool sw = swizzled(t);
    for (size_t i = 0; i < im.px.size(); i += 4) { u8* p = &im.px[i]; if (fmt == 16) { if (opaque) p[3] = p[0]; } else if (sw) { u8 q[4] = { 255, 255, 255, 255 }; for (int k = 0; k < 4; k++) if (t.swizzle[k] < 4) q[t.swizzle[k]] = p[k]; memcpy(p, q, 4); } }
}
void toNatural(Image& im, const Texture& t) { bool sw = swizzled(t); for (size_t i = 0; i < im.px.size(); i += 4) { u8* p = &im.px[i]; if (t.format == 16) { p[0] = p[1] = p[2] = p[3]; p[3] = 255; } else if (t.format == 17 || t.format == 67) { p[1] = p[2] = p[0]; p[3] = 255; } else if (sw) { u8 q[4]; for (int k = 0; k < 4; k++) q[k] = t.swizzle[k] < 4 ? p[t.swizzle[k]] : t.swizzle[k] == 5 ? 255 : 0; memcpy(p, q, 4); } } }

Bytes buildD3dtx(const Texture& o, const std::string& name, u32 w, u32 h, u32 fmt, const std::vector<Bytes>& mips) {
    if (o.faces != 1 || o.regions.size() != o.mips || o.layout) throw ParseError("Only ordinary 2D textures can be replaced."); Reader r(o.file); MetaHeader hd; hd.read(r); Writer b; size_t s = r.p; auto copy = [&](size_t to) { b.raw(r.d + s, to - s); s = to; };
    auto patch = [&](size_t at, u32 v) { copy(at); b.put(v); s = at + 4; }; r.skip(20); copy(r.p); size_t e = r.p + r.U32(); u32 l = r.U32(); r.skip(l); if (r.p != e) throw ParseError("Unexpected texture header."); b.put((u32)name.size() + 8); b.put((u32)name.size()); b.raw((const u8*)name.data(), name.size()); s = e;
    r.U32(); l = r.U32(); r.skip(l); r.F(); if (r.U8() == '1') { size_t q = r.p; u32 z = r.U32(); r.p = q; r.skip(z); } patch(r.p, (u32)mips.size()); patch(r.p + 4, w); patch(r.p + 8, h); patch(r.p + 20, fmt); r.skip(44); { size_t q = r.p; u32 z = r.U32(); r.p = q; r.skip(z); } r.skip(12);
    if (fmt != o.format) { patch(r.p, hasAlphaChannel(fmt) ? 2 : 0); if (fmt != 16) patch(r.p + 4, 0); } r.skip(8 + 16); for (int i = 0; i < 2; i++) { size_t q = r.p; u32 z = r.U32(); r.p = q; r.skip(z); }
    size_t tot = 0; for (auto& m : mips) tot += m.size(); u32 rc = r.U32(); copy(r.p - 4); b.put((u32)mips.size()); copy((s = r.p, r.p + 4)); b.put((u32)tot); r.skip(8 + (size_t)rc * 24); if (r.p != o.regions[0].off || r.p != o.file.size() - [&] { size_t t = 0; for (auto& g : o.regions) t += g.size; return t; }()) throw ParseError("Unexpected texture header.");
    for (int m = (int)mips.size() - 1; m >= 0; m--) { u32 pitch; size_t z = mipBytes(w >> m, h >> m, fmt, &pitch); if (z != mips[m].size()) throw ParseError("Wrong image size."); b.put(0u); b.put((u32)m); b.put(1u); b.put((u32)z); b.put(pitch); b.put((u32)z); }
    hd.defaultSize = (u32)b.b.size(); hd.asyncSize = (u32)tot; Writer f; hd.write(f); f.raw(b.b); for (int m = (int)mips.size() - 1; m >= 0; m--) f.raw(mips[m]); return f.b;
}
Bytes ddsWrite(const Texture& t) { // the pixel data exactly as the game stores it
    std::vector<const Texture::Region*> mp; for (u32 m = 0;; m++) { const Texture::Region* g = nullptr; for (auto& q : t.regions) if (!q.face && q.mip == m) g = &q; if (!g) break; mp.push_back(g); } if (mp.empty()) throw ParseError("The texture has no image data."); Writer w; u32 f = t.format, pitch; size_t top = mipBytes(t.w, t.h, f, &pitch); auto cc = [](const char* s) { u32 v; memcpy(&v, s, 4); return v; };
    w.put(cc("DDS ")); w.put(124u); w.put(0x1007u | (bc(f) ? 0x80000u : 8u) | (mp.size() > 1 ? 0x20000u : 0)); w.put(t.h); w.put(t.w); w.put(bc(f) ? (u32)top : oneChannel(f) ? t.w : pitch); w.put(0u); w.put((u32)mp.size()); for (int i = 0; i < 11; i++) w.put(0u); w.put(32u); u32 four = f == 64 ? cc("DXT1") : f == 65 ? cc("DXT3") : f == 66 ? cc("DXT5") : f == 67 ? cc("ATI1") : f == 68 ? cc("ATI2") : f == 70 || f == 71 ? cc("DX10") : 0;
    u32 pf[7] = { four ? 4u : f == 16 ? 2u : f == 17 ? 0x20000u : 0x41u, four, four ? 0 : oneChannel(f) ? 8u : 32u, 0, 0, 0, 0 }; if (f == 16) pf[6] = 255; else if (f == 17) pf[3] = 255; else if (!four) { pf[3] = f == 0 ? 0xff0000 : 0xff; pf[4] = 0xff00; pf[5] = f == 0 ? 0xff : 0xff0000; pf[6] = 0xff000000; } else if (!bc(f)) throw ParseError("This format cannot be stored in a DDS file."); if (!bc(f) && f != 0 && f != 10 && !oneChannel(f)) throw ParseError("This format cannot be stored in a DDS file.");
    for (u32 x : pf) w.put(x); w.put(0x1000u | (mp.size() > 1 ? 0x400008u : 0)); for (int i = 0; i < 4; i++) w.put(0u); if (four == cc("DX10")) { w.put(f == 70 ? 95u : t.gamma == 1 ? 99u : 98u); w.put(3u); w.put(0u); w.put(1u); w.put(0u); }
    for (u32 m = 0; m < mp.size(); m++) { const u8* p = t.file.data() + mp[m]->off; if (oneChannel(f)) { u32 a = std::max(1u, t.w >> m), h = std::max(1u, t.h >> m), pt; size_t need = mipBytes(a, h, f, &pt); if (mp[m]->size < need) pt = a; for (u32 y = 0; y < h; y++) w.raw(p + (size_t)y * pt, a); } else w.raw(p, mp[m]->size); } return w.b;
}
