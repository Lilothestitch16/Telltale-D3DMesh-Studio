// MikuMikuDance export: PMX 2.0 plus MikuMikuEffect shaders: one .fx per material, shared .fxsub files, and an .emd that assigns them.
#include "model.h"
#include "../stb/stb_image.h"
#include "../stb/stb_image_write.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
static const float UNIT = 12.5f; // one MMD unit is 8 cm
static const char FXSUB[] = R"FX(// Telltale Definitive Series look for MikuMikuEffect. Written by Telltale D3DMesh Studio.
// Each material's .fx sets its own values and then includes this file. It is not loaded on its own.

float4x4 WorldViewProjMatrix      : WORLDVIEWPROJECTION;
float4x4 WorldMatrix              : WORLD;
float4x4 LightWorldViewProjMatrix : WORLDVIEWPROJECTION < string Object = "Light"; >;
float3   LightDirection           : DIRECTION < string Object = "Light"; >;
float3   LightColor               : AMBIENT   < string Object = "Light"; >;
float3   CameraPosition           : POSITION  < string Object = "Camera"; >;
float4   MaterialDiffuse          : DIFFUSE   < string Object = "Geometry"; >;
bool     parthf;                                   // MMD's shadow mode 2
sampler  ShadowSampler : register(s0);             // MMD keeps its shadow map here

struct TT_V2P { float4 Pos : POSITION; float4 Shadow : TEXCOORD0; float2 Uv : TEXCOORD1; float3 Normal : TEXCOORD2; float3 World : TEXCOORD3; float2 Uv2 : TEXCOORD4; };

TT_V2P TT_VS(float4 pos : POSITION, float3 normal : NORMAL, float2 uv : TEXCOORD0, float4 uv2 : TEXCOORD1)
{
    TT_V2P o; o.Pos = mul(pos, WorldViewProjMatrix); o.Shadow = mul(pos + float4(normal * 0.1, 0), LightWorldViewProjMatrix); o.Uv = uv; o.Uv2 = uv2.xy;
    o.Normal = mul(normal, (float3x3)WorldMatrix); o.World = mul(pos, WorldMatrix).xyz; return o;
}

float TT_Shadow(float4 p)                          // 1 = lit, 0 = in shadow
{
    p.xyz /= p.w; float2 t = float2(1 + p.x, 1 - p.y) * 0.5; float r = 1;
    if (all(saturate(t) == t))
    {
        r = 0;
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)                            // nine samples soften the edge
        {
            float d = max(p.z - tex2Dlod(ShadowSampler, float4(t + float2(x, y) / 1536, 0, 0)).r, 0);
            r += 1 - saturate(d * (parthf ? 8000 * t.y : 1500) - 0.3);
        }
        r /= 9;
    }
    return r;
}

float3 TT_Linear(float3 c) { return pow(max(c, 0), 2.2); }
float3 TT_ToHsv(float3 c) { float4 K = float4(0, -1.0 / 3, 2.0 / 3, -1); float4 p = lerp(float4(c.bg, K.wz), float4(c.gb, K.xy), step(c.b, c.g)); float4 q = lerp(float4(p.xyw, c.r), float4(c.r, p.yzx), step(p.x, c.r)); float d = q.x - min(q.w, q.y); return float3(abs(q.z + (q.w - q.y) / (6 * d + 1e-10)), d / (q.x + 1e-10), q.x); }
float3 TT_ToRgb(float3 c) { float3 p = abs(frac(c.xxx + float3(1, 2.0 / 3, 1.0 / 3)) * 6 - 3); return c.z * lerp(float3(1, 1, 1), saturate(p - 1), c.y); }

struct TT_Surface { float3 albedo, specular, normalMap, lineColor; float gloss, alpha, hasNormal, ink; };

float4 TT_Shade(TT_Surface s, TT_V2P i, uniform bool selfShadow)
{
    float3 V = normalize(CameraPosition - i.World), L = normalize(-LightDirection), H = normalize(L + V);
    float3 dx = ddx(i.World), dy = ddy(i.World); float2 ux = ddx(i.Uv), uy = ddy(i.Uv);
    float3 face = cross(dx, dy); if (dot(face, V) < 0) face = -face;
    float3 Ng = normalize(i.Normal); if (dot(Ng, face) < 0) Ng = -Ng;                       // light the inside of clothes too
    float det = ux.x * uy.y - ux.y * uy.x; float sg = det < 0 ? -1 : 1;                      // tangents come from the UVs, as PMX has none
    float3 T = (dx * uy.y - dy * ux.y) * sg, B = (dy * ux.x - dx * uy.x) * sg; T -= Ng * dot(Ng, T); B -= Ng * dot(Ng, B);
    float3 N = Ng; float lt = dot(T, T), lb = dot(B, B);
    if (s.hasNormal > 0.5 && lt > 1e-20 && lb > 1e-20) N = normalize(T / sqrt(lt) * s.normalMap.x + B / sqrt(lb) * s.normalMap.y + Ng * s.normalMap.z);

    float3 key = KEY_LIGHT * LightColor / 0.604; float power = exp2(1 + 9 * s.gloss);        // 0.604 is MMD's default light
    float nl = saturate(dot(N, L)), nv = saturate(dot(N, V));
    if (selfShadow) nl *= TT_Shadow(i.Shadow);
    float3 rim = RIM_LIGHT * pow(1 - nv, 3) * saturate(0.5 + 0.5 * dot(N, -L)) * 4;
    float3 F = s.specular + (1 - s.specular) * pow(1 - saturate(dot(H, V)), 5);
    float3 c = s.albedo * lerp(GROUND_LIGHT, SKY_LIGHT, N.y * 0.5 + 0.5);
    c += (s.albedo + F * (power + 8) / 25 * pow(max(saturate(dot(N, H)), 1e-5), power)) * key * nl;
    c += (s.specular + 0.08) * rim;
#if GRAPHIC_BLACK
    float lit = dot(key * nl * 0.45 + rim * 0.25, float3(0.2126, 0.7152, 0.0722)), w = max(GRAPHIC_BLACK_SOFTNESS, 0.002);
    float black = (1 - smoothstep(GRAPHIC_BLACK_THRESHOLD - w, GRAPHIC_BLACK_THRESHOLD + w, lit)) * GRAPHIC_BLACK_STRENGTH;
    black *= 1 - smoothstep(GRAPHIC_BLACK_FADE_START, max(GRAPHIC_BLACK_FADE_END, GRAPHIC_BLACK_FADE_START + 0.01), distance(CameraPosition, i.World));
    c = lerp(c, 0, black);
#endif
    c = lerp(c, s.lineColor, s.ink);                                                         // on top of the light, so the lines stay pure black
    c *= EXPOSURE; c /= 1 + max(max(c.r, c.g), c.b) * 0.25;
    return float4(pow(max(c, 0), 1 / 2.2), s.alpha * MaterialDiffuse.a);
}

// ---- this material
#ifdef DIFFUSE_MAP
texture2D DiffuseTex < string ResourceName = DIFFUSE_MAP; int Miplevels = 0; >;
sampler2D DiffuseSmp = sampler_state { texture = <DiffuseTex>; MINFILTER = ANISOTROPIC; MAGFILTER = LINEAR; MIPFILTER = LINEAR; MAXANISOTROPY = 8; ADDRESSU = WRAP; ADDRESSV = WRAP; };
#endif
#ifdef NORMAL_MAP
texture2D NormalTex < string ResourceName = NORMAL_MAP; int Miplevels = 0; >;
sampler2D NormalSmp = sampler_state { texture = <NormalTex>; MINFILTER = ANISOTROPIC; MAGFILTER = LINEAR; MIPFILTER = LINEAR; MAXANISOTROPY = 8; ADDRESSU = WRAP; ADDRESSV = WRAP; };
#endif
#ifdef SPECULAR_MAP
texture2D SpecularTex < string ResourceName = SPECULAR_MAP; int Miplevels = 0; >;
sampler2D SpecularSmp = sampler_state { texture = <SpecularTex>; MINFILTER = LINEAR; MAGFILTER = LINEAR; MIPFILTER = LINEAR; ADDRESSU = WRAP; ADDRESSV = WRAP; };
#endif
#ifdef DETAIL_MAP
texture2D DetailTex < string ResourceName = DETAIL_MAP; int Miplevels = 0; >;
sampler2D DetailSmp = sampler_state { texture = <DetailTex>; MINFILTER = ANISOTROPIC; MAGFILTER = LINEAR; MIPFILTER = LINEAR; MAXANISOTROPY = 8; ADDRESSU = WRAP; ADDRESSV = WRAP; };
#endif

float4 PS(TT_V2P i, uniform bool selfShadow) : COLOR
{
    TT_Surface s; float4 t = float4(0.459, 0.448, 0.437, 1);
#ifdef DIFFUSE_MAP
    t = tex2D(DiffuseSmp, i.Uv);
#endif
    s.albedo = TT_Linear(t.rgb); s.alpha = SEE_THROUGH ? t.a : 1;
#ifdef HUE_SATURATION
    { float3 h = TT_ToHsv(s.albedo); h.x = frac(h.x + (HUE_SATURATION).x); h.y = saturate(h.y + (HUE_SATURATION).y); s.albedo = TT_ToRgb(h); }
#endif
#ifdef TONE_TINT
    s.albedo = lerp(s.albedo, dot(s.albedo, float3(0.2126, 0.7152, 0.0722)) * (TONE_TINT).rgb, saturate((TONE_TINT).a));
#endif
    s.albedo *= DIFFUSE_COLOR;
    s.ink = 0; s.lineColor = 0;
#ifdef DETAIL_MAP
    float d = tex2D(DetailSmp, DETAIL_UV_SET == 2 ? i.Uv2 : i.Uv).r;     // hand-inked lines, bright = ink
    if (DETAIL_IS_OUTLINE) { float w = max(fwidth(d), 0.02); d = smoothstep(0.5 - w, 0.5 + w, d); } else d = smoothstep(0.1, 0.6, d);
    s.ink = saturate(d * INK_LINES); s.lineColor = DETAIL_COLOR;
#endif
    s.normalMap = float3(0, 0, 1); s.hasNormal = 0;
#ifdef NORMAL_MAP
    s.normalMap = tex2D(NormalSmp, i.Uv).xyz * 2 - 1; s.normalMap.xy *= NORMAL_SIGN; s.hasNormal = 1;
#endif
    float4 sp = float4(0.037, 0.037, 0.037, 0.17);
#ifdef SPECULAR_MAP
    sp = tex2D(SpecularSmp, i.Uv); if (SPECULAR_IS_SRGB) sp.rgb = TT_Linear(sp.rgb);
#endif
    s.specular = sp.rgb * SPECULAR_COLOR; s.gloss = saturate((USE_GLOSS_MAP ? sp.a : 0.17) * GLOSS);
    return TT_Shade(s, i, selfShadow);
}
technique Object   < string MMDPass = "object";    > { pass Draw { VertexShader = compile vs_3_0 TT_VS(); PixelShader = compile ps_3_0 PS(false); } }
technique ObjectSS < string MMDPass = "object_ss"; > { pass Draw { VertexShader = compile vs_3_0 TT_VS(); PixelShader = compile ps_3_0 PS(true); } }

// Edges, ground shadows and the shadow map use MMD's own drawing.
)FX";

// ---- names MMD motions look for
struct JName { const char *game, *mmd; };
static const JName NAMES[] = { { "spine1", "上半身" }, { "spine2", "上半身2" }, { "spine3", "上半身3" }, { "pelvis", "下半身" }, { "neck", "首" }, { "head", "頭" }, { "shoulder", "肩" }, { "arm", "腕" }, { "elbow", "ひじ" }, { "wrist", "手首" }, { "leg", "足" }, { "knee", "ひざ" }, { "ankle", "足首" }, { "ball", "つま先" }, { "eyePivot", "目" },
    { "thumb1", "親指０" }, { "thumb2", "親指１" }, { "thumb3", "親指２" }, { "indexF1", "人指１" }, { "indexF2", "人指２" }, { "indexF3", "人指３" }, { "middleF1", "中指１" }, { "middleF2", "中指２" }, { "middleF3", "中指３" }, { "ringF1", "薬指１" }, { "ringF2", "薬指２" }, { "ringF3", "薬指３" }, { "pinkyF1", "小指１" }, { "pinkyF2", "小指２" }, { "pinkyF3", "小指３" } };
static std::string mmdName(const std::string& game) {
    std::string s = game, side; if (s.size() > 2 && (s.compare(s.size() - 2, 2, "_L") == 0 || s.compare(s.size() - 2, 2, "_R") == 0)) { side = s.back() == 'L' ? "左" : "右"; s.resize(s.size() - 2); }
    auto e = s.rfind("_eyePivot"); if (e != std::string::npos && e + 9 == s.size()) s = "eyePivot"; for (auto& n : NAMES) if (s == n.game) return side + n.mmd; return game;
}
static void text(Writer& w, const std::string& s) { // UTF-16LE with a byte count
    std::vector<u16> o; for (size_t i = 0; i < s.size();) { u8 c = s[i]; u32 v = c; int n = c < 0x80 ? 0 : c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : -1; if (n < 0 || i + n >= s.size() + (n == 0)) { i++; continue; } if (n) { v = c & (0x3F >> n); for (int k = 1; k <= n; k++) v = v << 6 | ((u8)s[i + k] & 0x3F); } i += n + 1; if (v >= 0x10000) { v -= 0x10000; o.push_back((u16)(0xD800 | v >> 10)); o.push_back((u16)(0xDC00 | (v & 1023))); } else o.push_back((u16)v); }
    w.put((u32)o.size() * 2); for (u16 x : o) w.put(x);
}
static std::string ascii(const std::string& s) { std::string o; for (u8 c : s) if (c < 0x80) o += isalnum(c) || strchr("-_. ()", c) ? (char)c : '_'; else if (c >= 0xC0) o += '_'; return o.empty() ? "model" : o; }
static std::string num(double v) { if (!std::isfinite(v)) v = 0; char b[40]; snprintf(b, sizeof b, "%.6g", v); for (char* p = b; *p; p++) if (*p == ',') *p = '.'; std::string s = b; return s.find_first_of(".e") == std::string::npos ? s + ".0" : s; }
static std::string col(const float* c) { return "float3(" + num(c[0]) + ", " + num(c[1]) + ", " + num(c[2]) + ")"; }
static Bytes opaque(const Bytes& png) { // MMD treats any alpha as transparency, but in the game's solid materials it holds other data
    int w, h, n; u8* p = stbi_load_from_memory(png.data(), (int)png.size(), &w, &h, &n, 3); if (!p) return png; Bytes o; stbi_write_png_to_func([](void* c, void* d, int n) { auto& b = *(Bytes*)c; b.insert(b.end(), (u8*)d, (u8*)d + n); }, &o, w, h, 3, p, w * 3); stbi_image_free(p); return o.empty() ? png : o;
}

struct PBone { std::string name, en; float p[3] = {}; int parent = -1; int tail = -1; float off[3] = {}; u16 flags = 0x1E; int target = -1, loops = 0; float limit = 0; struct Link { int bone; bool lim; }; std::vector<Link> links; };
void writePmx(const Model& m, const fs::path& p) {
    std::string stem = p.stem().u8string(), astem = ascii(stem); bool plain = astem == stem;
    // --- bones
    std::vector<PBone> B; std::vector<int> map; auto find = [&](const char* g) { for (size_t i = 0; i < B.size(); i++) if (B[i].en == g) return (int)i; return -1; };
    if (m.bones.empty()) { PBone c; c.name = "センター"; c.en = "center"; c.off[1] = 1; B.push_back(c); }
    else { bool jp = m.pmxNames; double one[3] = { 1, 1, 1 }; std::vector<Mat> G; if (jp) { PBone a; a.name = "全ての親"; a.en = "all parent"; a.tail = 1; B.push_back(a); PBone c; c.name = "センター"; c.en = "center"; c.parent = 0; c.p[1] = 8; c.off[1] = -1; B.push_back(c); }
        for (auto& b : m.bones) { double t[3], q[4]; for (int i = 0; i < 3; i++) t[i] = b.pos[i]; for (int i = 0; i < 4; i++) q[i] = b.rot[i]; Mat l = matTRS(t, q, one); G.push_back(b.parent >= 0 ? matMul(G[b.parent], l) : l); PBone o; o.en = b.name; o.name = jp ? mmdName(b.name) : b.name; for (int k = 0; k < 3; k++) o.p[k] = (float)G.back().m[12 + k] * UNIT * (k == 2 ? -1 : 1); o.parent = b.parent >= 0 ? map[b.parent] : jp ? 1 : -1; map.push_back((int)B.size()); B.push_back(o); }
        for (size_t i = 0; i < B.size(); i++) for (size_t c = i + 1; c < B.size(); c++) if (B[c].parent == (int)i && B[i].tail < 0) { std::string s = lower(B[c].en); if (s.find("twist") != std::string::npos) continue; float d = 0; for (int k = 0; k < 3; k++) d += fabsf(B[c].p[k] - B[i].p[k]); if (d > .01f && !(jp && i < 2)) B[i].tail = (int)c; }
        for (auto& b : B) { std::string s = lower(b.en); if (s.find("twist") != std::string::npos) b.flags &= ~8; if (b.tail < 0 && !b.off[0] && !b.off[1] && !b.off[2]) { float d[3] = { 0, .3f, 0 }; if (b.parent >= 0) { float l = 0; for (int k = 0; k < 3; k++) { d[k] = b.p[k] - B[b.parent].p[k]; l += d[k] * d[k]; } l = sqrtf(l); for (float& x : d) x = l > 1e-4f ? x / l * .3f : 0; if (l <= 1e-4f) d[1] = .3f; } memcpy(b.off, d, 12); } }
        if (jp) for (const char* s : { "L", "R" }) { std::string z = std::string("_") + s, j = *s == 'L' ? "左" : "右"; int leg = find(("leg" + z).c_str()), knee = find(("knee" + z).c_str()), an = find(("ankle" + z).c_str()), ball = find(("ball" + z).c_str()); if (leg < 0 || knee < 0 || an < 0) continue; PBone k; k.name = j + "足ＩＫ"; k.en = "leg IK" + z; memcpy(k.p, B[an].p, 12); k.parent = 0; k.off[2] = 1; k.flags = 0x3E; k.target = an; k.loops = 40; k.limit = 2; k.links = { { knee, true }, { leg, false } }; B.push_back(k); if (ball < 0) continue; PBone t; t.name = j + "つま先ＩＫ"; t.en = "toe IK" + z; memcpy(t.p, B[ball].p, 12); t.parent = (int)B.size() - 1; t.off[1] = -1; t.flags = 0x3E; t.target = ball; t.loops = 3; t.limit = 4; t.links = { { an, false } }; B.push_back(t); } }
    // --- which materials are drawn, solid ones first so see-through layers blend over them
    std::vector<std::vector<u32>> faces(m.mats.size() + 1); size_t nv = 0; int addUv = 0; std::vector<double> sx(m.mats.size() + 1), sy(sx); bool colours = false;
    for (auto& M : m.meshes) { addUv = std::max(addUv, M.uvLayers - 1); colours |= M.colors > 0; for (size_t t = 0; t < M.triMat.size(); t++) { int k = M.triMat[t] < 0 ? (int)m.mats.size() : M.triMat[t]; u32 i[3] = { M.idx[t * 3], M.idx[t * 3 + 1], M.idx[t * 3 + 2] }; faces[k].push_back((u32)nv + i[0]); faces[k].push_back((u32)nv + i[2]); faces[k].push_back((u32)nv + i[1]); /* mirrored space turns the winding round */
            if (M.tangents) { auto &a = M.v[i[0]], &b = M.v[i[1]], &c = M.v[i[2]]; float e[3], f[3], u1 = b.uv[0][0] - a.uv[0][0], v1 = b.uv[0][1] - a.uv[0][1], u2 = c.uv[0][0] - a.uv[0][0], v2 = c.uv[0][1] - a.uv[0][1], dt = u1 * v2 - u2 * v1; if (fabsf(dt) < 1e-12f) continue; for (int x = 0; x < 3; x++) { e[x] = b.p[x] - a.p[x]; f[x] = c.p[x] - a.p[x]; } float area = 0; for (int x = 0; x < 3; x++) area += fabsf(e[x] * f[(x + 1) % 3] - f[x] * e[(x + 1) % 3]); const float *n = a.n, *q = a.t; float w = q[3] < 0 ? -1.f : 1.f, bt[3] = { (n[1] * q[2] - n[2] * q[1]) * w, (n[2] * q[0] - n[0] * q[2]) * w, (n[0] * q[1] - n[1] * q[0]) * w }; double du = 0, dv = 0; for (int x = 0; x < 3; x++) { du += (e[x] * v2 - f[x] * v1) / dt * q[x]; dv += (f[x] * u1 - e[x] * u2) / dt * bt[x]; } sx[k] += du > 0 ? area : -area; sy[k] += dv > 0 ? area : -area; } } nv += M.v.size(); }
    addUv = std::max(0, std::min(4, addUv)); int cUv = colours && addUv < 4 ? addUv++ : -1; std::vector<int> order; for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < faces.size(); i++) if (!faces[i].empty() && (i < m.mats.size() && m.mats[i].alpha) == (pass == 1)) order.push_back((int)i);
    // --- textures
    std::string dir = "Tex"; std::vector<char> see(m.images.size(), 0), used(m.images.size(), 0); for (int i : order) if (i < (int)m.mats.size() && m.mats[i].color >= 0) { used[m.mats[i].color] = 1; if (m.mats[i].alpha) see[m.mats[i].color] = 1; } std::vector<std::string> path; std::error_code ec; if (!m.images.empty()) fs::create_directories(p.parent_path() / fs::u8path(dir), ec); std::map<std::string, int> taken;
    for (size_t i = 0; i < m.images.size(); i++) { std::string n = ascii(m.images[i].name); int k = taken[lower(n)]++; if (k) n += "_" + std::to_string(k + 1); writeFile(p.parent_path() / fs::u8path(dir) / fs::u8path(n + ".png"), used[i] && !see[i] ? opaque(m.images[i].png) : m.images[i].png); path.push_back(dir + "/" + n + ".png"); }
    std::vector<int> tex; auto texIdx = [&](int im) { if (im < 0) return -1; auto it = std::find(tex.begin(), tex.end(), im); if (it == tex.end()) { tex.push_back(im); return (int)tex.size() - 1; } return (int)(it - tex.begin()); }; for (int i : order) if (i < (int)m.mats.size()) texIdx(m.mats[i].color);
    // --- the file. Index sizes: vertices are unsigned, the rest keep -1 free.
    auto small = [](size_t n) { return n < 128 ? 1 : n < 32768 ? 2 : 4; }; int vs = nv <= 255 ? 1 : nv <= 65535 ? 2 : 4, ts = small(tex.size()), ms = small(order.size()), bs = small(B.size()); Writer w; auto idx = [&](int s, int64_t v) { if (s == 1) w.put((u8)v); else if (s == 2) w.put((u16)v); else w.put((u32)v); }; auto f3 = [&](const float* v) { for (int i = 0; i < 3; i++) w.put(v[i]); };
    w.raw((const u8*)"PMX ", 4); w.put(2.f); for (int v : { 8, 0, addUv, vs, ts, ms, bs, 1, 1 }) w.put((u8)v); text(w, stem); text(w, stem); std::string note = "Exported with Telltale D3DMesh Studio.\r\nThe Walking Dead: The Telltale Definitive Series. The model belongs to its owners."; for (int i = 0; i < addUv; i++) note += "\r\nAdditional UV " + std::to_string(i + 1) + ": " + (i == cUv ? "vertex colours" : "UV set " + std::to_string(i + 2)); text(w, note); text(w, note);
    w.put((u32)nv); for (auto& M : m.meshes) { std::vector<int> bm; for (auto& n : M.bones) { int k = 0; for (size_t i = 0; i < m.bones.size(); i++) if (m.bones[i].name == n) k = map[i]; bm.push_back(k); }
        for (auto& v : M.v) { float q[3] = { v.p[0] * UNIT, v.p[1] * UNIT, -v.p[2] * UNIT }, n[3] = { v.n[0], v.n[1], -v.n[2] }, l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); for (float& x : n) x = l > 1e-8f ? x / l : 0; if (l <= 1e-8f) n[1] = 1; f3(q); f3(n); w.put(v.uv[0][0]); w.put(v.uv[0][1]);
            for (int a = 0; a < addUv; a++) if (a == cUv) for (int k = 0; k < 4; k++) w.put(M.colors ? v.c[0][k] / 255.f : 1.f); else { w.put(a + 1 < M.uvLayers ? v.uv[a + 1][0] : 0.f); w.put(a + 1 < M.uvLayers ? v.uv[a + 1][1] : 0.f); w.put(0.f); w.put(0.f); }
            std::vector<std::pair<float, int>> k; if (M.skinned && !m.bones.empty()) for (int i = 0; i < 4; i++) if (v.w[i] > 0 && v.b[i] >= 0 && v.b[i] < (int)bm.size()) { bool dup = false; for (auto& e : k) if (e.second == bm[v.b[i]]) { e.first += v.w[i]; dup = true; } if (!dup) k.push_back({ v.w[i], bm[v.b[i]] }); } float s = 0; for (auto& e : k) s += e.first; std::sort(k.begin(), k.end(), [](auto& a, auto& b) { return a.first > b.first; });
            if (k.size() < 2 || s <= 0) { w.put((u8)0); idx(bs, k.empty() ? 0 : k[0].second); } else if (k.size() == 2) { w.put((u8)1); idx(bs, k[0].second); idx(bs, k[1].second); w.put(k[0].first / s); } else { w.put((u8)2); k.resize(4, { 0.f, 0 }); for (auto& e : k) idx(bs, e.second); for (auto& e : k) w.put(e.first / s); } w.put(1.f); } }
    size_t ni = 0; for (int i : order) ni += faces[i].size(); w.put((u32)ni); for (int i : order) for (u32 v : faces[i]) idx(vs, v);
    w.put((u32)tex.size()); for (int i : tex) { std::string s = path[i]; std::replace(s.begin(), s.end(), '/', '\\'); text(w, s); }
    w.put((u32)order.size()); for (int i : order) { static const ModelMat none; auto& t = i < (int)m.mats.size() ? m.mats[i] : none; std::string n = t.name.empty() ? "material" : t.name; text(w, n); text(w, n); float ink = t.alpha ? 0.f : 1.f; for (int k = 0; k < 3; k++) w.put(1.f); w.put(t.hidden ? 0.f : 1.f); for (int k = 0; k < 3; k++) w.put(.05f); w.put(8.f); for (int k = 0; k < 3; k++) w.put(.5f); w.put((u8)(1 | (t.alpha ? 0 : 2 | 4) | 8 | (ink > 0 ? 16 : 0))); for (int k = 0; k < 3; k++) w.put(0.f); w.put(1.f); w.put(.6f); idx(ts, texIdx(t.color)); idx(ts, -1); w.put((u8)0); w.put((u8)0); idx(ts, -1); text(w, ""); w.put((u32)faces[i].size()); }
    w.put((u32)B.size()); for (auto& b : B) { text(w, b.name); text(w, b.en); f3(b.p); idx(bs, b.parent); w.put(0u); w.put((u16)(b.flags | (b.tail >= 0 ? 1 : 0))); if (b.tail >= 0) idx(bs, b.tail); else f3(b.off); if (b.flags & 0x20) { idx(bs, b.target); w.put((u32)b.loops); w.put(b.limit); w.put((u32)b.links.size()); for (auto& l : b.links) { idx(bs, l.bone); w.put((u8)l.lim); if (l.lim) { float lo[3] = { -3.1415927f, 0, 0 }, hi[3] = { -.0087266f, 0, 0 }; f3(lo); f3(hi); } } } }
    w.put(0u); // morphs
    static const char* GN[][2] = { { "体", "Body" }, { "腕", "Arms" }, { "指", "Fingers" }, { "足", "Legs" }, { "顔", "Face" }, { "その他", "Other" } }; std::vector<std::vector<int>> gr(6); for (size_t i = 1; i < B.size(); i++) { std::string s = lower(B[i].en); auto has = [&](const char* k) { return s.find(k) != std::string::npos; }; if (!(B[i].flags & 8)) continue; bool side = s.size() > 2 && s[s.size() - 2] == '_'; int g = has("spine") || s == "neck" || s == "head" || s == "pelvis" || s == "center" || s == "root" ? 0 : has("thumb") || has("indexf") || has("middlef") || has("ringf") || has("pinky") ? 2 : has("mouth") || has("eye") || has("brow") || has("cheek") || has("nose") || has("jaw") || has("tongue") || has("lip") ? 4 : has("shoulder") || has("arm") || has("elbow") || has("wrist") ? 1 : side && (has("leg") || has("knee") || has("ankle") || has("heel") || has("ball") || has("toe")) ? 3 : 5; gr[g].push_back((int)i); }
    u32 ng = 2; for (auto& g : gr) ng += !g.empty(); w.put(ng); text(w, "Root"); text(w, "Root"); w.put((u8)1); w.put(1u); w.put((u8)0); idx(bs, 0); text(w, "表情"); text(w, "Exp"); w.put((u8)1); w.put(0u); for (int g = 0; g < 6; g++) if (!gr[g].empty()) { text(w, GN[g][0]); text(w, GN[g][1]); w.put((u8)0); w.put((u32)gr[g].size()); for (int i : gr[g]) { w.put((u8)0); idx(bs, i); } }
    w.put(0u); w.put(0u); writeFile(p, w.b); // no rigid bodies or joints
    if (!m.fx.on) return;
    // --- the effect. MMEffect loads an .emd with the model's name by itself; it gives every material its own .fx.
    auto& x = m.fx; std::string s; auto def = [&](const std::string& n, const std::string& v, const char* c = "") { s += "#define " + n + std::string(n.size() < 26 ? 26 - n.size() : 1, ' ') + v + (*c ? std::string("   // ") + c : "") + "\n"; };
    auto crlf = [](const std::string& a) { Bytes b; for (char c : a) { if (c == '\n') b.push_back('\r'); b.push_back((u8)c); } return b; }; auto safe = [](std::string n) { for (char& c : n) if (!isalnum((u8)c) && c != '-' && c != '_') c = '_'; return n; };
    std::string fdir = safe(astem) + "_fx"; fs::path fd = p.parent_path() / fdir; fs::create_directories(fd, ec);
    s = "// Shader settings for every material of " + astem + ".pmx. Written by Telltale D3DMesh Studio.\n// After changing a value, reload the model or update the effects in MMEffect.\n\n";
    def("GRAPHIC_BLACK", x.gb ? "1" : "0", "1 = the Definitive Series' heavy black shadows, 0 = off"); def("GRAPHIC_BLACK_THRESHOLD", num(x.gbThreshold), "higher = more black"); def("GRAPHIC_BLACK_SOFTNESS", num(x.gbSoft)); def("GRAPHIC_BLACK_STRENGTH", num(x.gbAlpha)); def("GRAPHIC_BLACK_FADE_START", num(x.gbNear * UNIT), "distance from the camera"); def("GRAPHIC_BLACK_FADE_END", num(x.gbFar * UNIT)); def("INK_LINES", num(x.detail), "strength of the drawn detail lines"); def("EXPOSURE", num(x.exposure)); def("KEY_LIGHT", col(x.key), "multiplied by MMD's light colour"); def("RIM_LIGHT", col(x.rim)); def("SKY_LIGHT", col(x.sky)); def("GROUND_LIGHT", col(x.ground));
    writeFile(fd / "TelltaleSettings.fxsub", crlf(s)); writeFile(fd / "TelltaleShader.fxsub", crlf(FXSUB));
    std::string emd = "[Info]\nVersion = 3\n\n[Effect]\nObj = none\n"; std::set<std::string> names;
    for (size_t o = 0; o < order.size(); o++) { static const ModelMat none; int k = order[o]; auto& t = k < (int)m.mats.size() ? m.mats[k] : none; std::string base = safe(ascii(t.name.empty() ? "material" : t.name)), n = base; for (int c = 2; !names.insert(lower(n)).second; c++) n = base + "_" + std::to_string(c);
        auto map2 = [&](const char* n, int im) { if (im >= 0) def(n, "\"../" + path[im] + "\""); }; s = "// MikuMikuEffect shader for the material \"" + ascii(t.name.empty() ? "material" : t.name) + "\" of " + astem + ".pmx. Written by Telltale D3DMesh Studio.\n// Settings shared by all materials are in TelltaleSettings.fxsub.\n#include \"TelltaleSettings.fxsub\"\n\n"; def("SEE_THROUGH", t.alpha ? "true" : "false"); map2("DIFFUSE_MAP", t.color); map2("NORMAL_MAP", t.normal); if (t.normal >= 0) def("NORMAL_SIGN", std::string("float2(") + (sx[k] < 0 ? "-1.0" : "1.0") + ", " + (sy[k] < 0 ? "-1.0" : "1.0") + ")"); map2("SPECULAR_MAP", t.spec); def("SPECULAR_IS_SRGB", t.specSrgb ? "true" : "false"); def("USE_GLOSS_MAP", t.glossMap ? "true" : "false"); map2("DETAIL_MAP", t.detail); def("DETAIL_UV_SET", t.detailUV == 1 ? "2" : "1"); def("DETAIL_IS_OUTLINE", t.detailSdf ? "true" : "false"); def("DIFFUSE_COLOR", col(t.diffuseColor)); def("DETAIL_COLOR", col(t.detailColor)); def("SPECULAR_COLOR", col(t.specColor)); def("GLOSS", num(t.glossScale)); if (t.hue || t.sat) def("HUE_SATURATION", "float2(" + num(t.hue) + ", " + num(t.sat) + ")"); if (t.tone) def("TONE_TINT", "float4(" + num(t.toneColor[0]) + ", " + num(t.toneColor[1]) + ", " + num(t.toneColor[2]) + ", " + num(t.tone) + ")"); s += "\n#include \"TelltaleShader.fxsub\"\n";
        writeFile(fd / (n + ".fx"), crlf(s)); emd += "Obj[" + std::to_string(o) + "] = " + fdir + "\\" + n + ".fx\n"; }
    fs::path ep = p; ep.replace_extension(".emd"); writeFile(ep, crlf(emd));
    // earlier versions wrote one .fx with the model's name, which MMEffect would also pick up
    fs::path old = p; old.replace_extension(".fx"); if (fs::exists(old, ec)) try { Bytes b = readFile(old); std::string h(b.begin(), b.begin() + std::min<size_t>(b.size(), 300)); if (h.find("Written by Telltale D3DMesh Studio") != std::string::npos) { fs::path to = old; to += ".old"; fs::rename(old, to, ec); } } catch (const std::exception&) {}
}
