// Animation, chore and phoneme table formats. The compressed pose layout follows TelltaleHydra / TelltaleChimera by Asil Zogby (MIT).
#include "anim.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
static const u64 T_POSE = crc64("CompressedSkeletonPoseKeys2"), T_POSE1 = crc64("CompressedSkeletonPoseKeys"), T_KTRANS = crc64("KeyframedValue<Transform>"), T_KFLOAT = crc64("KeyframedValue<float>");
static Bytes blockBytes(Reader& r) { size_t s = r.p; u32 n = r.U32(); if (n < 4) throw ParseError("Bad block size at offset " + std::to_string(s)); r.p = s; return r.bytes(n); } // size prefix included
static size_t openBlock(Reader& r) { size_t s = r.p; u32 n = r.U32(); if (n < 4 || n > r.n - s) throw ParseError("Bad block size at offset " + std::to_string(s)); return s + n; }
static void closeBlock(Reader& r, size_t e) { if (r.p != e) throw ParseError("Block size mismatch at offset " + std::to_string(r.p)); }
static std::string bstr(Reader& r) { size_t e = openBlock(r); u32 n = r.count(1); Bytes b = r.bytes(n); closeBlock(r, e); return std::string(b.begin(), b.end()); }
static void bstr(Writer& w, const std::string& s) { w.put((u32)s.size() + 8); w.put((u32)s.size()); w.raw((const u8*)s.data(), s.size()); }
static bool boolIn(Reader& r) { u8 c = r.U8(); if (c != '0' && c != '1') throw ParseError("Bad true/false value at offset " + std::to_string(r.p - 1)); return c == '1'; }
static void boolOut(Writer& w, bool b) { w.put((u8)(b ? '1' : '0')); }

// ---------------------------------------------------------------- keyframed values
static VT valueType(u64 t) {
    static const std::unordered_map<u64, VT> M = [] { std::unordered_map<u64, VT> m; auto a = [&](const char* n, VT v) { m[crc64("KeyframedValue<" + std::string(n) + ">")] = v; addName("KeyframedValue<" + std::string(n) + ">"); };
        a("float", VT::Float); a("int", VT::Int); a("bool", VT::Bool); a("Symbol", VT::Symbol); a("Vector2", VT::Vec2); a("Vector3", VT::Vec3); a("Vector4", VT::Vec4); a("Quaternion", VT::Quat); a("Color", VT::Color); a("Transform", VT::Transform); a("String", VT::String);
        for (auto h : { "PhonemeTable", "D3DMesh", "T3Texture", "PropertySet", "Animation", "Chore", "Scene", "SoundData", "Skeleton", "WalkBoxes", "Font", "SoundEventData", "SoundEventSnapshotData" }) a(("Handle<" + std::string(h) + ">").c_str(), VT::Handle);
        for (auto o : { "PhonemeKey", "AutoActStatus", "ScriptEnum", "LocationInfo", "Polar", "CompressedPathBlockingValue::CompressedPathInfoKey" }) a(o, VT::Other); return m; }();
    auto i = M.find(t); return i == M.end() ? VT::None : i->second;
}
static Bytes value(Reader& r, VT t) { switch (t) { case VT::Float: case VT::Int: return r.bytes(4); case VT::Bool: return r.bytes(1); case VT::Symbol: case VT::Vec2: return r.bytes(8); case VT::Vec3: return r.bytes(12); case VT::Vec4: case VT::Quat: case VT::Color: return r.bytes(16); default: return blockBytes(r); } }
static float f32(const Bytes& b, size_t o = 0) { float f = 0; if (o + 4 <= b.size()) memcpy(&f, &b[o], 4); return f; }
float AnimValue::num(const Bytes& b) const { return vt == VT::Float ? f32(b) : 0; }
u64 AnimValue::handle(const AnimKey& k) const { u64 h = 0; if (vt == VT::Handle && k.v.size() >= 12) memcpy(&h, &k.v[4], 8); if (vt == VT::Symbol && k.v.size() >= 8) memcpy(&h, &k.v[0], 8); return h; }
float AnimValue::at(float t, float def) const {
    if (vt != VT::Float || keys.empty()) return def; if (t <= keys[0].t) return f32(keys[0].v); if (t >= keys.back().t) return f32(keys.back().v);
    size_t i = 1; while (i + 1 < keys.size() && keys[i].t <= t) i++; auto &a = keys[i - 1], &b = keys[i]; if (!a.lerp || a.tan == 1 || b.t <= a.t) return f32(a.v); return f32(a.v) + (f32(b.v) - f32(a.v)) * (t - a.t) / (b.t - a.t);
}
static void readKeys(Reader& r, AnimValue& v) {
    size_t e = openBlock(r), e2 = openBlock(r); v.inName = r.U64(); v.inFlags = r.U32(); closeBlock(r, e2); closeBlock(r, e); v.mn = value(r, v.vt); v.mx = value(r, v.vt); e = openBlock(r); u32 n = r.count(10); v.keys.resize(n);
    for (auto& k : v.keys) { k.t = r.F(); k.lerp = boolIn(r); k.tan = r.U32(); k.v = value(r, v.vt); } closeBlock(r, e);
}
static void writeKeys(Writer& w, const AnimValue& v) {
    size_t a = w.beginBlock(), b = w.beginBlock(); w.put(v.inName); w.put(v.inFlags); w.endBlock(b); w.endBlock(a); w.raw(v.mn); w.raw(v.mx); a = w.beginBlock(); w.put((u32)v.keys.size()); for (auto& k : v.keys) { w.put(k.t); boolOut(w, k.lerp); w.put(k.tan); w.raw(k.v); } w.endBlock(a);
}

// ---------------------------------------------------------------- compressed poses
static const double R2 = 1.41421356237309505, H2 = .70710678118654752;
static void norm(double* q) { double l = sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]); if (l > 1e-12) for (int i = 0; i < 4; i++) q[i] /= l; }
static void qmul(const double* a, const double* b, double* o) { double t[4] = { a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2] }; memcpy(o, t, sizeof t); }
// header (96 bytes): min/range of delta moves, delta turns and full moves, time range, bone count, sample size. Then samples, bone names, one word per key.
static void decodePose(AnimValue& v) {
    Reader r(v.raw); float h[19]; for (float& x : h) x = r.F(); u32 bones = r.U32(), size = r.U32(); r.skip(12); if (bones > 0xfff || size % 16) throw ParseError("The compressed pose has an unknown layout."); r.need((size_t)size + bones * 8); Reader s(v.raw.data(), 96 + size, 96); r.p = 96 + size; v.tracks.assign(bones, {}); for (auto& t : v.tracks) t.bone = r.U64(); v.order.clear();
    struct Q { double v[4][3]; int n = 4; } st[4]; if ((r.n - r.p) % 4) throw ParseError("The compressed pose has an unknown layout.");
    while (r.p < r.n) { u32 k = r.U32(); bool delta = k >> 31, rot = k >> 30 & 1; u32 sw = k >> 28 & 3, b = k >> 16 & 0xfff; if (b >= bones) throw ParseError("A key refers to a bone that does not exist."); Q& q = st[rot * 2 + delta];
        if (q.n == 4) { u32 lo[4], hi[4] = {}; for (u32& x : lo) x = s.U32(); if (!delta) for (u32& x : hi) x = s.U32(); for (int i = 0; i < 4; i++) { u32 c[3] = { lo[i] & 1023, lo[i] >> 10 & 2047, lo[i] >> 21 }, d[3] = { hi[i] & 1023, hi[i] >> 10 & 2047, hi[i] >> 21 }; for (int j = 0; j < 3; j++) { double u = delta ? c[j] / (j ? 2047. : 1023.) : (d[j] * (j ? 2048. : 1024.) + c[j]) / (j ? 4194303. : 1048575.); const float* m = h + (delta ? rot ? 6 : 0 : 12); q.v[i][j] = !delta && rot ? u * R2 - H2 : u * m[3 + j] + m[j]; } } q.n = 0; }
        double* c = q.v[q.n++]; PoseKey p; p.t = (float)((k & 0xffff) / 65535. * h[18]); auto& T = v.tracks[b]; auto& L = rot ? T.rot : T.pos;
        if (!rot) for (int i = 0; i < 3; i++) p.v[i] = (float)(c[i] + (delta && !L.empty() ? L.back().v[i] : 0)); else { double o[4], w = sqrt(std::max(0., 1 - c[0] * c[0] - c[1] * c[1] - c[2] * c[2])); if (delta) { double d[4] = { c[0], c[1], c[2], w }, a[4] = { 0, 0, 0, 1 }; if (!L.empty()) for (int i = 0; i < 4; i++) a[i] = L.back().v[i]; qmul(a, d, o); } else { o[(sw + 3) & 3] = w; for (int i = 0; i < 3; i++) o[(sw + i) & 3] = c[i]; } norm(o); for (int i = 0; i < 4; i++) p.v[i] = (float)o[i]; }
        for (float x : p.v) if (!std::isfinite(x)) throw ParseError("The compressed pose holds invalid numbers."); L.push_back(p); v.order.push_back({ b, rot }); }
}
static Bytes encodePose(const AnimValue& v, float length) { // every key is written in full rather than as a difference
    struct K { float t; bool rot; u32 b; const float* v; }; std::vector<K> ks; for (int rot = 0; rot < 2; rot++) for (size_t b = 0; b < v.tracks.size(); b++) for (auto& k : rot ? v.tracks[b].rot : v.tracks[b].pos) ks.push_back({ k.t, rot == 1, (u32)b, k.v }); std::stable_sort(ks.begin(), ks.end(), [](const K& a, const K& b) { return a.t < b.t; });
    float mn[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, mx[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX }, last = 0; bool any = false, frames = true; for (auto& k : ks) { last = std::max(last, k.t); frames &= fabsf(k.t * 30 - roundf(k.t * 30)) < 2e-3f; if (!k.rot) { any = true; for (int i = 0; i < 3; i++) { mn[i] = std::min(mn[i], k.v[i]); mx[i] = std::max(mx[i], k.v[i]); } } } if (!any) for (int i = 0; i < 3; i++) mn[i] = mx[i] = 0;
    float range = last <= 0 ? 0 : frames && last < 2184 ? 65535 / 30.f : std::max(last, length); std::vector<u32> data; size_t base[2] = {}; int n[2] = { 4, 4 }; std::vector<u32> head;
    for (auto& k : ks) { int q = k.rot; if (n[q] == 4) { base[q] = data.size(); data.resize(data.size() + 8); n[q] = 0; } double u[3]; u32 sw = 0; if (!q) for (int i = 0; i < 3; i++) u[i] = mx[i] > mn[i] ? (k.v[i] - (double)mn[i]) / ((double)mx[i] - mn[i]) : 0; else { double c[4] = { k.v[0], k.v[1], k.v[2], k.v[3] }; norm(c); int big = 3; for (int i = 0; i < 3; i++) if (fabs(c[i]) > fabs(c[big]) + 1e-9) big = i; double s = c[big] < 0 ? -1 : 1; sw = (big + 1) & 3; for (int i = 0; i < 3; i++) u[i] = (c[(sw + i) & 3] * s + H2) / R2; }
        u32 c[3]; for (int i = 0; i < 3; i++) c[i] = (u32)llrint(std::min(1., std::max(0., u[i])) * (i ? 4194303. : 1048575.)); u32* d = &data[base[q] + n[q]++]; d[0] = (c[0] & 1023) | (c[1] & 2047) << 10 | (c[2] & 2047) << 21; d[4] = c[0] >> 10 | (c[1] >> 11) << 10 | (c[2] >> 11) << 21; head.push_back((u32)q << 30 | sw << 28 | k.b << 16 | (range > 0 ? (u32)lrintf(std::min(1.f, k.t / range) * 65535) : 0)); }
    Writer w; for (int i = 0; i < 12; i++) w.put(0.f); for (float x : mn) w.put(x); for (int i = 0; i < 3; i++) w.put(mx[i] - mn[i]); w.put(range); w.put((u32)v.tracks.size()); w.put((u32)data.size() * 4); for (int i = 0; i < 3; i++) w.put(0u); for (u32 x : data) w.put(x); for (auto& t : v.tracks) w.put(t.bone); for (u32 x : head) w.put(x); return w.b;
}

// ---------------------------------------------------------------- animation
AnimValue* Anim::find(u64 n) { for (auto& v : values) if (v.name == n) return &v; return nullptr; }
void Anim::read(Reader& r) {
    version = r.U32(); if (version < 4 || version > 5) throw ParseError("Unsupported animation version " + std::to_string(version) + "."); flags = r.U32(); name = r.U64(); length = r.F(); additive = r.F(); if (boolIn(r)) throw ParseError("This animation carries tool data that is not supported."); values.clear(); rest.clear(); typeInfo.clear();
    size_t e = openBlock(r); Reader q(r.d, e, r.p); r.p = e; u32 n = q.count(8); restCount = n; bufSize = q.U32(); u32 nt = q.count(12); struct T { u64 t; u16 n, v; }; std::vector<T> ty; u32 sum = 0; for (u32 i = 0; i < nt; i++) { T t; t.t = q.U64(); t.n = q.get<u16>(); t.v = q.get<u16>(); ty.push_back(t); sum += t.n; typeInfo.push_back({ t.t, t.n | (u32)t.v << 16 }); } if (sum != n) throw ParseError("The animation's value counts do not add up.");
    size_t at = q.p; bool ok = true; 
    try { for (auto& t : ty) for (int i = 0; i < t.n; i++) { AnimValue v; v.type = t.t; v.version = t.v; v.vt = valueType(t.t); if (t.t == T_POSE || t.t == T_POSE1) { u32 z = q.U32(); v.raw = q.bytes(z); if (t.t == T_POSE) try { decodePose(v); v.form = AnimValue::Pose; } catch (const ParseError&) { v.tracks.clear(); } } else if (v.vt != VT::None) { readKeys(q, v); v.form = AnimValue::Keys; } else throw ParseError("Unknown value type"); values.push_back(std::move(v)); at = q.p; }
        for (auto& v : values) v.flags = q.U32(); noNames = 0; if (n) { noNames = q.get<u16>(); if (!noNames) for (auto& v : values) v.name = q.U64(); } if (q.p != e) throw ParseError("Unexpected data after the animation."); } catch (const ParseError&) { ok = false; }
    if (!ok) { rest.assign(r.d + at, r.d + e); if (values.empty() && rest.empty()) throw ParseError("The animation could not be read."); for (auto& v : values) if (v.form == AnimValue::Keys) { v.name = v.inName; v.flags = v.inFlags; } }
}
void Anim::write(Writer& w) const {
    w.put(version); w.put(flags); w.put(name); w.put(length); w.put(additive); boolOut(w, false); size_t b = w.beginBlock(); w.put(partial() ? restCount : (u32)values.size()); size_t bufAt = w.b.size(); w.put(bufSize);
    if (partial()) { w.put((u32)typeInfo.size()); for (auto& t : typeInfo) { w.put(t.first); w.put(t.second); } } else { size_t cAt = w.b.size(); u32 n = 0; w.put(0u); for (size_t i = 0; i < values.size();) { size_t j = i; while (j < values.size() && values[j].type == values[i].type && values[j].version == values[i].version) j++; w.put(values[i].type); w.put((u16)(j - i)); w.put(values[i].version); n++; i = j; } memcpy(&w.b[cAt], &n, 4); }
    bool ed = false; u32 buf = 0; for (auto& v : values) { if (v.form == AnimValue::Keys) { writeKeys(w, v); continue; } ed |= v.edited; Bytes d = v.edited ? encodePose(v, length) : v.raw; w.put((u32)d.size()); w.raw(d); buf += ((u32)d.size() + 31) & ~31u; } if (ed) memcpy(&w.b[bufAt], &buf, 4);
    if (partial()) w.raw(rest); else { for (auto& v : values) w.put(v.flags); if (!values.empty()) { w.put(noNames); if (!noNames) for (auto& v : values) w.put(v.name); } } w.endBlock(b);
}
static Bytes finish(const MetaHeader& h0, const Bytes& body) { MetaHeader h = h0; h.defaultSize = (u32)body.size(); Writer w; h.write(w); w.raw(body); return w.b; }
static Reader start(const Bytes& f, MetaHeader& h) { Reader r(f); h.read(r); if (h.debugSize || h.asyncSize || h.defaultSize > f.size() - r.p) throw ParseError("Unexpected section sizes in the file header."); return Reader(f.data(), r.p + h.defaultSize, r.p); }
void AnimFile::read(const Bytes& f) { Reader r = start(f, hdr); a.read(r); trailing.assign(r.d + r.p, r.d + r.n); }
Bytes AnimFile::write() const { Writer w; a.write(w); w.raw(trailing); return finish(hdr, w.b); }

static void lerpKey(const std::vector<PoseKey>& k, float t, bool rot, float* o) {
    if (k.empty()) return; size_t i = std::upper_bound(k.begin(), k.end(), t, [](float t, const PoseKey& k) { return t < k.t; }) - k.begin(); int n = rot ? 4 : 3; if (i == 0) { memcpy(o, k[0].v, n * 4); return; } if (i == k.size()) { memcpy(o, k.back().v, n * 4); return; }
    auto &a = k[i - 1], &b = k[i]; float f = b.t > a.t ? (t - a.t) / (b.t - a.t) : 0, s = 1; if (rot) { float d = 0; for (int j = 0; j < 4; j++) d += a.v[j] * b.v[j]; s = d < 0 ? -1.f : 1.f; } float l = 0; for (int j = 0; j < n; j++) { o[j] = a.v[j] * (1 - f) + b.v[j] * f * s; l += o[j] * o[j]; } if (rot && l > 1e-12f) for (int j = 0; j < 4; j++) o[j] /= sqrtf(l);
}
static float restLen(const Joint& j) { return sqrtf(j.pos[0] * j.pos[0] + j.pos[1] * j.pos[1] + j.pos[2] * j.pos[2]); }
void sampleAnim(const Anim& a, float t, const std::vector<Joint>& J, std::vector<JointPose>& out) {
    out.assign(J.size(), {}); std::unordered_map<u64, int> by; for (size_t i = 0; i < J.size(); i++) by[J[i].name] = (int)i;
    for (auto& v : a.values) { if (v.form == AnimValue::Pose) for (auto& T : v.tracks) { auto it = by.find(T.bone); if (it == by.end()) continue; auto& p = out[it->second]; if (!T.pos.empty()) { lerpKey(T.pos, t, false, p.pos); float l = restLen(J[it->second]); for (float& x : p.pos) x *= l; p.hasPos = true; } if (!T.rot.empty()) { lerpKey(T.rot, t, true, p.rot); p.hasRot = true; } }
        else if (v.vt == VT::Transform && !v.keys.empty()) { auto it = by.find(v.name); if (it == by.end()) continue; size_t i = 0; while (i < v.keys.size() && v.keys[i].t <= t) i++; auto get = [&](size_t k, PoseKey& q, PoseKey& p) { q.t = p.t = v.keys[k].t; auto& b = v.keys[k].v; for (int j = 0; j < 4; j++) q.v[j] = f32(b, 4 + j * 4); for (int j = 0; j < 3; j++) p.v[j] = f32(b, 20 + j * 4); }; std::vector<PoseKey> q(1), p(1); get(i ? i - 1 : 0, q[0], p[0]); if (i && i < v.keys.size() && v.keys[i - 1].lerp) { q.push_back({}); p.push_back({}); get(i, q[1], p[1]); }
            auto& o = out[it->second]; lerpKey(q, t, true, o.rot); lerpKey(p, t, false, o.pos); if (v.flags & 0x200) for (float& x : o.pos) x *= restLen(J[it->second]); o.hasPos = o.hasRot = true; } }
    for (auto& p : out) { float s = 0; for (float x : p.rot) s += x * x; for (float x : p.pos) s += x; if (!std::isfinite(s) || (p.hasRot && s == 0)) p = {}; }
}
std::vector<u64> animBones(const Anim& a) { std::vector<u64> r; for (auto& v : a.values) { if (v.form == AnimValue::Pose) for (auto& t : v.tracks) r.push_back(t.bone); else if (v.vt == VT::Transform) r.push_back(v.name); } return r; }
static bool same(float a, float b) { return fabsf(a - b) < .0011f; }
std::vector<float> animTimes(const Anim& a, u64 bone) { std::vector<float> r; auto add = [&](float t) { r.push_back(t); }; for (auto& v : a.values) { if (v.form == AnimValue::Pose) for (auto& t : v.tracks) if (!bone || t.bone == bone) { for (auto& k : t.pos) add(k.t); for (auto& k : t.rot) add(k.t); } if (v.vt == VT::Transform && (!bone || v.name == bone)) for (auto& k : v.keys) add(k.t); }
    std::sort(r.begin(), r.end()); r.erase(std::unique(r.begin(), r.end(), [](float a, float b) { return same(a, b); }), r.end()); return r; }

// ---- editing
static void sampleTrack(AnimValue& v, PoseTrack*& T, u64 bone) { T = nullptr; for (auto& t : v.tracks) if (t.bone == bone) T = &t; }
static void put(std::vector<PoseKey>& L, float t, const float* v, int n) { PoseKey k; k.t = t; memcpy(k.v, v, n * 4); for (auto& x : L) if (same(x.t, t)) { memcpy(x.v, k.v, 16); return; } L.insert(std::upper_bound(L.begin(), L.end(), t, [](float t, const PoseKey& k) { return t < k.t; }), k); }
void setPoseKey(Anim& a, const Joint& j, float t, const float* pos, const float* rot) {
    if (a.partial()) throw ParseError("This animation has parts that cannot be decoded, so its keys cannot be edited."); t = std::max(0.f, t); float l = restLen(j);
    for (auto& v : a.values) if (v.vt == VT::Transform && v.name == j.name) { AnimKey k; k.t = t; Writer w; w.put(32u); for (int i = 0; i < 4; i++) w.put(rot[i]); for (int i = 0; i < 3; i++) w.put(v.flags & 0x200 ? (l > 1e-6f ? pos[i] / l : 0.f) : pos[i]); k.v = w.b; for (auto& x : v.keys) if (same(x.t, t)) { x.v = k.v; return; } auto at = std::upper_bound(v.keys.begin(), v.keys.end(), t, [](float t, const AnimKey& k) { return t < k.t; }); if (!v.keys.empty()) { k.lerp = v.keys[0].lerp; k.tan = v.keys[0].tan; } v.keys.insert(at, k); return; }
    AnimValue* v = nullptr; PoseTrack* T = nullptr; for (auto& x : a.values) if (x.form == AnimValue::Pose) { PoseTrack* q; sampleTrack(x, q, j.name); if (q) { v = &x; T = q; } else if (!v) v = &x; } if (!v) throw ParseError("This animation has no skeleton pose to add keys to."); if (!T) { if (v->tracks.size() >= 0xfff) throw ParseError("Too many bones."); v->tracks.push_back({}); T = &v->tracks.back(); T->bone = j.name; }
    float p[3]; for (int i = 0; i < 3; i++) p[i] = l > 1e-6f ? pos[i] / l : 0; put(T->pos, t, p, 3); put(T->rot, t, rot, 4); v->edited = true;
}
int removePoseKeys(Anim& a, u64 bone, float t) { int n = 0; if (a.partial()) return 0; for (auto& v : a.values) { if (v.form == AnimValue::Pose) { for (auto& T : v.tracks) if (!bone || T.bone == bone) for (auto* L : { &T.pos, &T.rot }) if (L->size() > 1) { auto it = std::remove_if(L->begin(), L->end(), [&](const PoseKey& k) { return same(k.t, t); }); if (it == L->end() || it == L->begin()) continue; n += (int)(L->end() - it); L->erase(it, L->end()); v.edited = true; } } else if (v.vt == VT::Transform && (!bone || v.name == bone) && v.keys.size() > 1) { auto it = std::remove_if(v.keys.begin(), v.keys.end(), [&](const AnimKey& k) { return same(k.t, t); }); if (it != v.keys.begin()) { n += (int)(v.keys.end() - it); v.keys.erase(it, v.keys.end()); } } } return n; }
void movePoseKeys(Anim& a, float from, float to) { if (a.partial()) return; to = std::max(0.f, to); for (auto& v : a.values) { if (v.form == AnimValue::Pose) for (auto& T : v.tracks) for (auto* L : { &T.pos, &T.rot }) { bool hit = false; for (auto& k : *L) if (same(k.t, from)) { k.t = to; hit = true; } if (hit) { v.edited = true; std::stable_sort(L->begin(), L->end(), [](const PoseKey& a, const PoseKey& b) { return a.t < b.t; }); } } else if (v.vt == VT::Transform) { for (auto& k : v.keys) if (same(k.t, from)) k.t = to; std::stable_sort(v.keys.begin(), v.keys.end(), [](const AnimKey& a, const AnimKey& b) { return a.t < b.t; }); } } }
void retime(Anim& a, float len) { if (a.partial() || !(len > 0) || !(a.length > 0)) return; float f = len / a.length; for (auto& v : a.values) { for (auto& k : v.keys) k.t *= f; for (auto& T : v.tracks) for (auto* L : { &T.pos, &T.rot }) for (auto& k : *L) if (k.t > 0) { k.t *= f; v.edited = true; } } a.length = len; }

// ---------------------------------------------------------------- chores
void PropBlock::read(Reader& r) { size_t s = r.p; size_t e = openBlock(r); Reader q(r.d, e, r.p); ok = false; try { ps.read(q); ok = q.p == e; } catch (const ParseError&) {} raw.clear(); if (!ok) raw.assign(r.d + s, r.d + e); r.p = e; }
void PropBlock::write(Writer& w) const { if (!ok) { w.raw(raw); return; } size_t b = w.beginBlock(); ps.write(w); w.endBlock(b); }
static ChoreRes readRes(Reader& r) {
    ChoreRes o; o.version = r.U32(); if (o.version != 2) throw ParseError("Unsupported chore resource version " + std::to_string(o.version) + "."); o.name = r.U64(); o.length = r.F(); o.priority = (int)r.U32(); o.flags = r.U32(); o.group = bstr(r); size_t e = openBlock(r); o.object = r.U64(); o.hasType = r.p != e; if (o.hasType) o.objType = r.U64(); closeBlock(r, e);
    e = openBlock(r); { Reader q(r.d, e, r.p); o.control.read(q); r.p = q.p; } closeBlock(r, e); e = openBlock(r); u32 n = r.count(13); for (u32 i = 0; i < n; i++) { ChoreBlock b; b.start = r.F(); b.end = r.F(); b.loop = boolIn(r); b.scale = r.F(); o.blocks.push_back(b); } closeBlock(r, e);
    o.noPose = boolIn(r); o.embedded = boolIn(r); o.enabled = boolIn(r); o.isAgent = boolIn(r); for (bool& b : o.view) b = boolIn(r); o.props.read(r); o.include = blockBytes(r); o.aa = blockBytes(r); return o;
}
static void writeRes(Writer& w, const ChoreRes& o) {
    w.put(o.version); w.put(o.name); w.put(o.length); w.put(o.priority); w.put(o.flags); bstr(w, o.group); size_t b = w.beginBlock(); w.put(o.object); if (o.hasType) w.put(o.objType); w.endBlock(b); b = w.beginBlock(); o.control.write(w); w.endBlock(b); b = w.beginBlock(); w.put((u32)o.blocks.size()); for (auto& x : o.blocks) { w.put(x.start); w.put(x.end); boolOut(w, x.loop); w.put(x.scale); } w.endBlock(b);
    boolOut(w, o.noPose); boolOut(w, o.embedded); boolOut(w, o.enabled); boolOut(w, o.isAgent); for (bool v : o.view) boolOut(w, v); o.props.write(w); w.raw(o.include); w.raw(o.aa); w.raw(o.embed);
}
static ChoreAgent readAgent(Reader& r) {
    ChoreAgent a; a.name = bstr(r); a.flags = r.U32(); size_t e = openBlock(r); u32 n = r.count(4); while (n--) a.res.push_back((int)r.U32()); closeBlock(r, e); e = openBlock(r); a.attach = boolIn(r); a.attachTo = bstr(r); a.attachNode = bstr(r); for (float& x : a.pos) x = r.F(); for (float& x : a.quat) x = r.F(); a.keepWorld = boolIn(r); a.leaveAttached = boolIn(r); closeBlock(r, e); a.binding = blockBytes(r); a.rule = blockBytes(r); return a;
}
static void writeAgent(Writer& w, const ChoreAgent& a) {
    bstr(w, a.name); w.put(a.flags); size_t b = w.beginBlock(); w.put((u32)a.res.size()); for (int i : a.res) w.put(i); w.endBlock(b); b = w.beginBlock(); boolOut(w, a.attach); bstr(w, a.attachTo); bstr(w, a.attachNode); for (float x : a.pos) w.put(x); for (float x : a.quat) w.put(x); boolOut(w, a.keepWorld); boolOut(w, a.leaveAttached); w.endBlock(b); w.raw(a.binding); w.raw(a.rule);
}
void Chore::body(Reader& r) {
    name = bstr(r); flags = r.U32(); length = r.F(); nRes = r.U32(); nAgents = r.U32(); editor.read(r); scene = bstr(r); renderDelay = (int)r.U32(); localize = blockBytes(r); depends = blockBytes(r); if (boolIn(r)) throw ParseError("This chore carries tool data that is not supported."); walk = blockBytes(r); res.clear(); agents.clear(); rest.clear(); size_t at = r.p;
    try { if (nRes > 100000 || nAgents > 100000) throw ParseError("Implausible counts"); for (u32 i = 0; i < nRes; i++) { at = r.p; ChoreRes o = readRes(r); if (o.embedded) { size_t s = r.p; u64 t = r.U64(); r.U64(); static const u64 T_CH = crc64("Chore"); if (t == T_CH) { Chore c; c.body(r); if (c.partial()) throw ParseError("Undecoded chore inside this one"); } o.embed.assign(r.d + s, r.d + r.p); } res.push_back(std::move(o)); at = r.p; }
        for (u32 i = 0; i < nAgents; i++) { at = r.p; agents.push_back(readAgent(r)); at = r.p; } for (auto& a : agents) for (int i : a.res) if (i < 0 || i >= (int)res.size()) throw ParseError("An agent uses a resource that does not exist");
    } catch (const ParseError&) { if (r.p == at && agents.size() == nAgents) agents.clear(); rest.assign(r.d + at, r.d + r.n); if (rest.empty()) throw; r.p = r.n; }
}
void Chore::read(const Bytes& f) { Reader r = start(f, hdr); body(r); if (r.p != r.n) throw ParseError("Unexpected data at the end of the chore."); }
Bytes Chore::write() const {
    Writer w; bstr(w, name); w.put(flags); w.put(length); w.put(partial() ? nRes : (u32)res.size()); w.put(partial() ? nAgents : (u32)agents.size()); editor.write(w); bstr(w, scene); w.put(renderDelay); w.raw(localize); w.raw(depends); boolOut(w, false); w.raw(walk); for (auto& o : res) writeRes(w, o); for (auto& a : agents) writeAgent(w, a); w.raw(rest); return finish(hdr, w.b);
}
AnimValue* choreCurve(ChoreRes& r, const char* which) { u64 h = crc64(which); for (auto& v : r.control.values) if (v.name == h && v.vt == VT::Float) return &v; return nullptr; }
void setCurve(AnimValue& v, const std::vector<std::pair<float, float>>& ks) { AnimKey proto; if (!v.keys.empty()) { proto.lerp = v.keys[0].lerp; proto.tan = v.keys[0].tan; } v.keys.clear(); for (auto& k : ks) { AnimKey n = proto; n.t = k.first; n.v.resize(4); memcpy(&n.v[0], &k.second, 4); v.keys.push_back(n); } }
static AnimValue curve(const char* n, u32 flags, std::vector<std::pair<float, float>> k) { AnimValue v; v.form = AnimValue::Keys; v.type = T_KFLOAT; v.vt = VT::Float; v.name = v.inName = crc64(n); v.flags = v.inFlags = flags; v.mn = Bytes(4, 0); float one = 1; v.mx.resize(4); memcpy(&v.mx[0], &one, 4); setCurve(v, k); return v; }
int choreAdd(Chore& c, int agent, u64 anm, float len, float start) {
    if (c.partial()) throw ParseError("This chore has parts that cannot be decoded, so resources cannot be added."); static const u64 T_AN = crc64("Animation"); ChoreRes n; for (auto& r : c.res) if (r.objType == T_AN && !r.embedded) { n = r; break; } // an existing animation supplies the engine settings
    float e = .001f, end = start + len; if (n.objType != T_AN) { n = ChoreRes(); n.objType = T_AN; Writer w; w.put(8u); w.put(0u); n.include = n.aa = w.b; n.props.ok = true; n.props.ps.version = 2; n.props.ps.flags = 4; n.props.ps.parents = { 0x7794872168207aebull }; }
    n.name = n.object = anm; n.length = len; n.enabled = true; n.isAgent = false; Anim ctl; ctl.values = { curve("Additive", 0x06100000, {}), curve("time", 0x01100000, { { start, 0.f }, { end, 1.f } }), curve("contribution", 0x02100000, { { start + std::min(e, len / 4), 1.f }, { end - std::min(e, len / 4), 1.f } }) }; n.control = ctl; n.blocks = { { start, end, 1.f, false } };
    c.res.push_back(n); int id = (int)c.res.size() - 1; if (agent >= 0 && agent < (int)c.agents.size()) c.agents[agent].res.push_back(id); c.length = std::max(c.length, end); return id;
}
void choreRemove(Chore& c, int res) { if (c.partial() || res < 0 || res >= (int)c.res.size()) return; c.res.erase(c.res.begin() + res); for (auto& a : c.agents) { a.res.erase(std::remove(a.res.begin(), a.res.end(), res), a.res.end()); for (int& i : a.res) if (i > res) i--; } }

// ---------------------------------------------------------------- phoneme tables
void PhonemeTable::read(const Bytes& f) {
    Reader r = start(f, hdr); name = bstr(r); contribution = r.F(); size_t e = openBlock(r); u32 n = r.count(44); this->e.clear(); auto h = [&] { size_t e = openBlock(r); u64 v = r.U64(); closeBlock(r, e); return v; }; for (u32 i = 0; i < n; i++) { Phoneme p; p.key = r.U64(); size_t b = openBlock(r); p.anm = h(); p.chore = h(); closeBlock(r, b); p.contribution = r.F(); p.time = r.F(); this->e.push_back(p); } closeBlock(r, e); trailing.assign(r.d + r.p, r.d + r.n);
}
Bytes PhonemeTable::write() const { Writer w; bstr(w, name); w.put(contribution); size_t b = w.beginBlock(); w.put((u32)e.size()); for (auto& p : e) { w.put(p.key); w.put(28u); w.put(12u); w.put(p.anm); w.put(12u); w.put(p.chore); w.put(p.contribution); w.put(p.time); } w.endBlock(b); w.raw(trailing); return finish(hdr, w.b); }
void learnPhonemeNames(PhonemeTable& t) {
    for (auto n : { "aa", "ae", "ah", "ao", "aw", "ay", "b", "ch", "d", "dh", "eh", "er", "ey", "f", "g", "hh", "ih", "iy", "jh", "k", "l", "m", "n", "ng", "ow", "oy", "p", "r", "s", "t", "uh", "uw", "v", "w", "y", "z", "zh", "default", "ee", "fv", "i", "ll", "mm", "nn", "o", "sh", "th", "u", "a", "e", "rest", "sil" }) addName(n);
    std::string s = t.name; size_t d = s.rfind('.'); if (d != std::string::npos) s.resize(d); size_t u = s.find('_'); if (s.compare(0, 2, "sk") == 0 && u != std::string::npos) s = s.substr(u + 1); // sk54_kenny202NormalA -> kenny200_phoneme_aa_normalA.anm
    size_t i = 0; while (i < s.size() && !isdigit((u8)s[i])) i++; std::string who = s.substr(0, i), num; while (i < s.size() && isdigit((u8)s[i])) num += s[i++]; std::string mood = s.substr(i); std::vector<std::string> ids = { who, who + num }; if (num.size() == 3) for (char c = '0'; c <= '9'; c++) { ids.push_back(who + num[0] + "0" + c); ids.push_back(who + c + "00"); }
    std::vector<std::string> moods = { "" }; if (!mood.empty()) { mood[0] = (char)tolower(mood[0]); moods.push_back("_" + mood); } for (auto m : { "normal", "angry", "sad", "happy", "fear", "disgust", "surprise", "thinking" }) for (char c = 'A'; c <= 'D'; c++) moods.push_back(std::string("_") + m + c);
    for (auto& p : t.e) { auto* k = findName(p.key); if (!k) continue; std::string kn = *k; for (u64 h : { p.anm, p.chore }) if (h && !findName(h)) { bool hit = false; for (auto& a : ids) { for (auto& m : moods) { for (auto e : { ".anm", ".chore" }) { std::string n = a + "_phoneme_" + kn + m + e; if (crc64(n) == h) { addName(n); hit = true; } } if (hit) break; } if (hit) break; } } }
}
