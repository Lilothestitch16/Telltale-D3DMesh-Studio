#include "core.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <set>
#include "../stb/stb_image.h"

// ---------------------------------------------------------------- names
static u64* crcTable() {
    static u64 T[256]; static bool ok = false;
    if (!ok) { for (int i = 0; i < 256; i++) { u64 c = (u64)i << 56; for (int k = 0; k < 8; k++) c = (c >> 63) ? (c << 1) ^ 0x42F0E1EBA9EA3693ull : c << 1; T[i] = c; } ok = true; }
    return T;
}
u64 crc64(const char* s, u64 c) {
    const u64* T = crcTable();
    for (; *s; s++) { u8 ch = (u8)*s; if (ch >= 'A' && ch <= 'Z') ch += 32; c = (c << 8) ^ T[(c >> 56) ^ ch]; }
    return c;
}
static std::unordered_map<u64, std::string>& names() { static std::unordered_map<u64, std::string> m; return m; }
void addName(const std::string& s) { if (!s.empty()) names().emplace(crc64(s), s); }
const std::string* findName(u64 h) { auto i = names().find(h); return i == names().end() ? nullptr : &i->second; }
std::string hex64(u64 h) { char b[24]; snprintf(b, sizeof b, "%016llx", (unsigned long long)h); return b; }
std::string nameOf(u64 h) { if (!h) return ""; auto* s = findName(h); return s ? *s : hex64(h); }
u64 symbolFromText(const std::string& in) {
    size_t a = in.find_first_not_of(" \t\r\n"), b = in.find_last_not_of(" \t\r\n");
    if (a == std::string::npos) return 0;
    std::string s = in.substr(a, b - a + 1);
    if (s.size() == 16 && s.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) return strtoull(s.c_str(), nullptr, 16);
    addName(s); return crc64(s);
}
extern const unsigned char g_names_z[]; extern const int g_names_z_len, g_names_len;
static int addLines(const char* p, size_t n) {
    int k = 0; const char* e = p + n;
    while (p < e) { auto q = (const char*)memchr(p, '\n', e - p); if (!q) q = e; auto z = q; while (z > p && (z[-1] == '\r' || z[-1] == ' ')) z--; if (z > p) { addName(std::string(p, z)); k++; } p = q + 1; }
    return k;
}
bool loadEmbeddedNames() {
    names().reserve(230000);
    std::vector<char> out(g_names_len);
    if (stbi_zlib_decode_buffer(out.data(), (int)out.size(), (const char*)g_names_z, g_names_z_len) != g_names_len) return false;
    addLines(out.data(), out.size()); addName("kenny_eyePatch"); addName("Group - Visible"); addName("Scene: Location Info"); addName("Walk Animation - Idle"); addName("LightEnv Reflection Texture"); addName("group.prop"); return true;
}
// .HashDB: count, then (hash, zero-terminated name) pairs. Texture lists leave out the extension that is part of the hash.
static int addHashDb(const Bytes& b) {
    Reader r(b); u32 n = r.count(9); int k = 0; for (u32 i = 0; i < n; i++) { u64 h = r.U64(); auto* z = (const u8*)memchr(r.d + r.p, 0, r.n - r.p); if (!z) throw ParseError("The name list ends too early."); std::string s((const char*)r.d + r.p, (const char*)z); r.p = z - r.d + 1; if (s.empty() || findName(h)) continue; if (crc64(s) != h) { if (crc64(s + ".d3dtx") != h) continue; /* misspelt entry */ s += ".d3dtx"; } addName(s); k++; } return k;
}
int loadNamesFile(const fs::path& p) { try { Bytes b = readFile(p); if (lower(p.extension().u8string()) == ".hashdb") return addHashDb(b); return addLines((const char*)b.data(), b.size()); } catch (...) { return 0; } }
const char* slotLabel(u64 h) {
    // The original strings for these are not known; the labels describe the role the slot plays.
    switch (h) {
    case 0x0991f38122befde5ull: return "(Emitter Enabled)";
    case 0x180233916bcdfaa2ull: return "(Probe Extents Max)";
    case 0xc1073a089d64dcb0ull: return "(Probe Extents Min)";
    case 0x22aa444b1685b050ull: return "(Enable Probes)";
    case 0x352833d1c5c2bef0ull: return "(Viewport Size)";
    case 0x37124e09bf119821ull: return "(Render Into Cube Maps)";
    case 0x3b0e78bbe6416f32ull: return "(Shadow Uses Low LOD)";
    case 0x3c8f7076b8a088abull: return "(Share Skeleton)";
    case 0x3c9f750984fe7a7bull: return "(Emitter Global Alpha)";
    case 0x49fbfd0c452944c3ull: return "(Emitter Geometry Scale)";
    case 0x4b8f414f5ff37f07ull: return "(Enlighten Volume Size)";
    case 0x7fe1242d47a94e0aull: return "(Walk Speed Scale)";
    case 0x9563b3acb13d5345ull: return "(EnvLight Casts Shadow)";
    case 0xa32e5c2979b23bb8ull: return "(Sound Minimum Distance)";
    case 0xd03e269d5ddc687bull: return "(Sound Maximum Distance)";
    case 0xaef3248f77dd875eull: return "(Alpha Multiply)";
    case 0xb82e7086bef70a46ull: return "(Render Fog Enabled)";
    case 0xbae4b0c44bba5e29ull: return "(Enable Reflection)";
    case 0xbc10559c3fea4037ull: return "(Alpha Antialiasing)";
    case 0xc9c5da73551a1b1full: return "(Render Fog Near Plane)";
    case 0xe5af72caaaffb604ull: return "(Render Fog Far Plane)";
    case 0xdf995d22268b9631ull: return "(Render Fog Color)";
    case 0xf0d36674428cbd4aull: return "(Render Fog Override)";
    case 0xd0a61612beb021daull: return "(Cinematic Light Rig)";
    case 0xdc607b71ad2b21c3ull: return "(Emitter Effect Scale)";
    case 0xeaf8071864c15dd5ull: return "(Lit By EnvLights)";
    case 0xec80c69483349522ull: return "(Sound Play)";
    case 0xfa106c068456cc1dull: return "(Sound Loop)";
    case 0xf2c98ebf158aad7cull: return "(Viewport Camera)";
    case 0xcdab21b527f20135ull: return "(Scene: Location)";
    case 0x3f380050afd9f81full: case 0x436206e68a9e7ccaull: return "(Normal Map B)";
    case 0x94a590de74b1f5c1ull: return "(Diffuse Texture B)";
    case 0x62c4957578189f07ull: return "(Occlusion Texture)";
    case 0x120621d5fad4c090ull: return "(Specular Texture B)";
    case 0xbdb4c92a546fb889ull: return "(Emissive Texture B)";
    case 0x64fba83e34dd3959ull: return "(Gloss Texture)";
    case 0xa45200a222dc2d80ull: return "(Thickness Texture)";
    case 0x7498a5f1b80ad419ull: return "(Alternate Normal Map)";
    case 0xdc6e83a0253f163aull: return "(LOD Diffuse Texture)";
    case 0xdf7e412256e87e74ull: return "(Detail Texture B)";
    case 0xbdcd25f20f4199e3ull: return "(Packed Detail Texture)";
    case 0x963ee638083014f1ull: return "(Detail Normal Map)";
    case 0xa13d14fbb436f23bull: case 0xf340c5690ce9e059ull: return "(Wrinkle Normal Map)";
    case 0x817afd5302445b8bull: return "(Microdetail Diffuse)";
    case 0xcb5b9a7f52168a41ull: return "(Microdetail Normal)";
    case 0x533f479d08bf0e5eull: return "(Rain Fall Texture)";
    case 0x9836970882a34f02ull: return "(Anisotropy Texture)";
    case 0xbcc4a9dd5d3f69e1ull: return "(character base material)";
    } return nullptr;
}
std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }

Bytes readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary | std::ios::ate); if (!f) throw ParseError("Could not open the file.");
    auto n = (std::streamoff)f.tellg(); if (n < 0) throw ParseError("Could not read the file."); Bytes b((size_t)n); f.seekg(0); f.read((char*)b.data(), n);
    if (!f && n) throw ParseError("Could not read the file."); return b;
}
void writeFile(const fs::path& p, const Bytes& b) {
    fs::path t = p; t += ".tmp";
    { std::ofstream f(t, std::ios::binary | std::ios::trunc); if (!f) throw ParseError("Could not write to that folder. It may be read-only."); f.write((const char*)b.data(), b.size()); f.close(); if (!f) throw ParseError("Writing failed. The disk may be full."); }
    std::error_code ec; fs::rename(t, p, ec);
    if (ec) { std::error_code e2; fs::remove(t, e2); throw ParseError("Could not replace the file: " + ec.message()); }
}

// ---------------------------------------------------------------- MetaStream
void MetaHeader::read(Reader& r) {
    magic = r.U32();
    if (magic != 0x4D535636 && magic != 0x4D535635) throw ParseError("Not a supported Telltale file (expected an MSV5 or MSV6 header).");
    defaultSize = r.U32(); debugSize = r.U32(); asyncSize = r.U32();
    u32 n = r.count(12); classes.clear();
    for (u32 i = 0; i < n; i++) { u64 h = r.U64(); u32 v = r.U32(); classes.push_back({ h, v }); }
}
void MetaHeader::write(Writer& w) const {
    w.put(magic); w.put(defaultSize); w.put(debugSize); w.put(asyncSize); w.put((u32)classes.size());
    for (auto& c : classes) { w.put(c.first); w.put(c.second); }
}

// ---------------------------------------------------------------- property sets
PT propType(u64 h) {
    static std::unordered_map<u64, PT> m;
    if (m.empty()) {
        m[0x0b350ed3e60a3a82] = PT::Handle; m[0x13058734f0a0b42f] = m[0xf70a9218630d4ff4] = PT::SymbolArray; m[0xf297790770c35a97] = PT::IntMap;
        auto a = [](PT t, std::initializer_list<const char*> l) { for (auto s : l) { m[crc64(s)] = t; m[crc64((std::string("class ") + s).c_str())] = t; } };
        a(PT::Float, { "float" }); a(PT::Int, { "int", "int32", "long", "unsigned int", "uint32", "unsigned long", "Flags" }); a(PT::Bool, { "bool" });
        a(PT::Vec2, { "Vector2" }); a(PT::Vec3, { "Vector3" }); a(PT::Vec4, { "Vector4" }); a(PT::Quat, { "Quaternion" }); a(PT::Color, { "Color" });
        a(PT::Transform, { "Transform" }); a(PT::BBox, { "BoundingBox" }); a(PT::Sphere, { "Sphere" }); a(PT::Range, { "TRange<float>" }); a(PT::Rect, { "Rect" });
        a(PT::Symbol, { "Symbol" }); a(PT::String, { "String" }); a(PT::PropSet, { "PropertySet" }); a(PT::MatData, { "T3MaterialData" }); a(PT::Enlighten, { "T3MaterialEnlightenPrecomputeParams" });
        a(PT::Handle, { "Handle<Animation>", "Handle<AudioData>", "Handle<BlendGraph>", "Handle<Chore>", "Handle<D3DMesh>", "Handle<Dlg>", "Handle<EventStoragePage>", "Handle<Font>", "Handle<ParticleSprite>",
            "Handle<PhonemeTable>", "Handle<PropertySet>", "Handle<Rules>", "Handle<Scene>", "Handle<Skeleton>", "Handle<SoundData>", "Handle<SoundEventData>", "Handle<SoundEventSnapshotData>",
            "Handle<SoundReverbDefinition>", "Handle<StyleGuide>", "Handle<T3Texture>", "Handle<TransitionMap>", "Handle<WalkBoxes>" });
        a(PT::Enum, { "BlendMode", "T3BlendMode",
#include "enums.inc"
            "EnumT3MaterialLightModelType" });
        a(PT::Location, { "LocationInfo" }); a(PT::AnimOrChore, { "AnimOrChore" }); a(PT::StringMap, { "Map<String,String,Less<String>>" }); a(PT::SymbolMap, { "Map<Symbol,Symbol,Less<Symbol>>" }); for (auto n : { "Animation", "Chore", "D3DMesh", "SoundData", "T3Texture", "Skeleton", "Scene", "PropertySet", "LightProbeData", "StyleGuide", "ParticleSprite" }) { std::string h = std::string("Handle<") + n + ">", l = "DCArray<" + h + ">"; m[crc64(h)] = PT::Handle; m[crc64(l)] = PT::SymbolArray; addName(h); addName(l); }
        a(PT::MeshEnlighten, { "MeshSceneEnlightenData" }); a(PT::EnlSystem, { "EnlightenModule::EnlightenSystemSettings" }); a(PT::EnlPrim, { "EnlightenModule::EnlightenPrimitiveSettings" }); a(PT::String, { "ScriptEnum:ReticleActions" });
        a(PT::Enum, { "LightType", "EnlightenModule::EnumeUpdateMethod", "EnlightenModule::EnumeProbeResolution", "EnumT3LightEnvEnlightenBakeBehavior", "EnlightenModule::EnumeInstanceType", "EnlightenModule::EnumeQualityWithDefault", "EnlightenModule::EnumeQuality", "EnumT3LightEnvBakeOnStatic", "NavCam::EnumMode" }); a(PT::Int, { "FlagsT3LightEnvGroupSet", "T3LightEnvLOD" });
        for (auto n : { "DCArray<Handle<Chore>>", "Handle<LightProbeData>", "DCArray<Handle<SoundData>>", "Map<int,String,Less<int>>", "LocationInfo", "AnimOrChore", "LightType", "Map<String,String,Less<String>>", "Map<Symbol,Symbol,Less<Symbol>>", "Set<Symbol,Less<Symbol>>", "ScriptEnum:ReticleActions", "EnlightenModule::EnumeUpdateMethod", "EnlightenModule::EnumeProbeResolution", "EnumT3LightEnvEnlightenBakeBehavior", "EnlightenModule::EnumeInstanceType", "EnlightenModule::EnumeQualityWithDefault", "EnlightenModule::EnumeQuality", "EnumT3LightEnvBakeOnStatic", "NavCam::EnumMode", "FlagsT3LightEnvGroupSet", "T3LightEnvLOD", "Footsteps::FootstepBank", "MeshSceneEnlightenData", "EnlightenModule::EnlightenSystemSettings", "EnlightenModule::EnlightenPrimitiveSettings" }) addName(n);
        a(PT::StringArray, { "DCArray<String>" }); a(PT::SymbolArray, { "Set<Symbol,Less<Symbol>>", "DCArray<Symbol>", "DCArray<Handle<PropertySet>>" }); a(PT::IntArray, { "DCArray<int>" }); a(PT::FloatArray, { "DCArray<float>" }); a(PT::BoolArray, { "DCArray<bool>" });
    }
    auto i = m.find(h); return i == m.end() ? PT::Unknown : i->second;
}
static size_t fixedSize(PT t) {
    switch (t) { case PT::Float: case PT::Int: case PT::Enum: return 4; case PT::Bool: return 1; case PT::Vec2: case PT::Range: case PT::Symbol: case PT::Handle: case PT::Enlighten: return 8;
    case PT::Vec3: return 12; case PT::Vec4: case PT::Quat: case PT::Color: case PT::Sphere: case PT::Rect: return 16; case PT::BBox: return 24; case PT::Transform: return 28; case PT::AnimOrChore: return 24; case PT::MeshEnlighten: return 28; case PT::EnlSystem: return 17; default: return 0; }
}
Value::Value(const Value& o) : raw(o.raw), sub(o.sub ? std::make_shared<PropSet>(*o.sub) : nullptr) {}
Value& Value::operator=(const Value& o) { if (this != &o) { raw = o.raw; sub = o.sub ? std::make_shared<PropSet>(*o.sub) : nullptr; } return *this; }
// Strings appear either as [len][chars] or as [block size][len][chars]; the original form is kept.
static bool strBlocked(const u8* d, size_t n) { if (n < 8) return false; u32 a, b; memcpy(&a, d, 4); memcpy(&b, d + 4, 4); return a >= 8 && b == a - 8 && a <= n; }
std::string Value::str() const { size_t o = strBlocked(raw.data(), raw.size()) ? 4 : 0; u32 l = at<u32>(o); if (o + 4 + l > raw.size()) return ""; return std::string((const char*)raw.data() + o + 4, l); }
void Value::setStr(const std::string& s) { bool bl = strBlocked(raw.data(), raw.size()); Writer w; if (bl) w.put((u32)s.size() + 8); w.put((u32)s.size()); w.raw((const u8*)s.data(), s.size()); raw = w.b; }
bool Location::read(const Value& v) { try { Reader r(v.raw, 0); u32 z = r.U32(), n = r.U32(); if (z != n + 8) return false; Bytes b = r.bytes(n); agent.assign(b.begin(), b.end()); node = r.U64(); if (r.U32() != 32) return false; for (float& x : q) x = r.F(); for (float& x : p) x = r.F(); return true; } catch (const ParseError&) { return false; } }
void Location::write(Value& v) const { Writer w; w.put((u32)agent.size() + 8); w.put((u32)agent.size()); w.raw((const u8*)agent.data(), agent.size()); w.put(node); w.put((u32)32); for (float x : q) w.put(x); for (float x : p) w.put(x); v.raw = w.b; }
Value defaultValue(PT t) {
    Value v; if (size_t n = fixedSize(t)) v.raw.assign(n, 0);
    if (t == PT::Bool) v.raw[0] = '1';
    if (t == PT::Color) { float c[4] = { 1, 1, 1, 1 }; memcpy(v.raw.data(), c, 16); }
    if (t == PT::Quat || t == PT::Transform) v.set(1.f, 12);
    if (t == PT::String || t == PT::StringArray || t == PT::SymbolArray || t == PT::IntArray || t == PT::FloatArray || t == PT::BoolArray || t == PT::StringMap || t == PT::SymbolMap || t == PT::IntMap) v.raw.assign(4, 0);
    if (t == PT::Location) Location().write(v);
    if (t == PT::AnimOrChore) { v.set((u32)12, 0); v.set((u32)12, 12); }
    if (t == PT::PropSet) v.sub = std::make_shared<PropSet>();
    return v;
}
void PropSet::read(Reader& r, int depth) {
    if (depth > 16) throw ParseError("Property sets are nested too deeply.");
    version = r.U32(); flags = r.U32();
    if (version < 1 || version > 2) throw ParseError("Unsupported property set version " + std::to_string(version) + ".");
    size_t start = r.p; u32 bs = r.U32(); if (bs < 4) throw ParseError("Bad property block size."); size_t end = start + bs; if (end > r.n) throw ParseError("Property block runs past the end of the file.");
    Reader q(r.d, end, r.p);
    u32 np = q.count(8); parents.clear(); groups.clear(); tail.clear(); tailGroups = 0; embedded.reset();
    for (u32 i = 0; i < np; i++) parents.push_back(q.U64());
    if (version == 1) { if (q.p != end) throw ParseError("Unexpected data after the parent list."); start = end; r.p = end; bs = r.U32(); end = start + bs; if (bs < 4 || end > r.n) throw ParseError("Bad property block size."); q = Reader(r.d, end, r.p); }
    u32 nt = q.U32();
    for (u32 gi = 0; gi < nt; gi++) {
        size_t gstart = q.p; TypeGroup g; bool ok = true;
        try {
            g.type = q.U64(); u32 n = q.count(8); PT t = propType(g.type); size_t fx = fixedSize(t);
            if (t == PT::Unknown) ok = false;
            for (u32 i = 0; ok && i < n; i++) {
                Entry e; e.key = q.U64(); size_t s = q.p;
                if (fx) q.skip(fx);
                else if (t == PT::String) { if (strBlocked(q.d + q.p, q.n - q.p)) q.skip(4); u32 l = q.U32(); q.skip(l); }
                else if (t == PT::MatData) { size_t z = matDataSize(q.d + q.p, q.n - q.p); q.skip(z); }
                else if (t == PT::PropSet) { e.v.sub = std::make_shared<PropSet>(); e.v.sub->read(q, depth + 1); s = q.p; }
                else if (t == PT::Location) { u32 z = q.U32(); if (z < 8) throw ParseError("Bad attachment."); q.skip(z - 4); q.skip(8); z = q.U32(); if (z != 32) throw ParseError("Bad attachment."); q.skip(28); }
                else if (t == PT::EnlPrim) { u32 z = q.U32(); if (z < 8) throw ParseError("Bad string."); q.skip(z - 4 + 24); }
                else if (t == PT::IntMap) { u32 c = q.count(8); while (c--) { q.skip(4); u32 l = q.U32(); q.skip(l); } }
                else if (t == PT::StringMap) { u32 c = q.count(8); while (c--) for (int k = 0; k < 2; k++) { u32 l = q.U32(); q.skip(l); } }
                else if (t == PT::SymbolMap) { u32 c = q.count(16); q.skip(c * 16); }
                else if (t == PT::StringArray) { u32 c = q.count(4); while (c--) { u32 l = q.U32(); q.skip(l); } }
                else { size_t es = t == PT::SymbolArray ? 8 : t == PT::BoolArray ? 1 : 4; u32 c = q.count(es); q.skip(c * es); }
                e.v.raw.assign(q.d + s, q.d + q.p); g.e.push_back(std::move(e));
            }
        } catch (const ParseError&) { ok = false; }
        if (!ok) { q.p = gstart; tailType = g.type; tailGroups = nt - gi; tail.assign(q.d + gstart, q.d + end); q.p = end; break; }
        groups.push_back(std::move(g));
    }
    if (!tailGroups) {
        if (flags & 0x400) { size_t at = q.p; try { embedded = std::make_shared<PropSet>(); embedded->read(q, depth + 1); } catch (const ParseError&) { embedded.reset(); q.p = at; } }
        if (q.p < end) tail.assign(q.d + q.p, q.d + end);
    }
    r.p = end;
}
void PropSet::write(Writer& w) const {
    w.put(version); w.put(flags); size_t b = w.beginBlock(); w.put((u32)parents.size()); for (u64 p : parents) w.put(p);
    if (version == 1) { w.endBlock(b); b = w.beginBlock(); }
    w.put((u32)groups.size() + tailGroups);
    for (auto& g : groups) { w.put(g.type); w.put((u32)g.e.size()); for (auto& e : g.e) { w.put(e.key); if (e.v.sub) e.v.sub->write(w); else w.raw(e.v.raw); } }
    if (embedded) embedded->write(w);
    w.raw(tail); w.endBlock(b);
}
Entry* PropSet::find(u64 key, u64* type) { for (auto& g : groups) for (auto& e : g.e) if (e.key == key) { if (type) *type = g.type; return &e; } return nullptr; }
void PropSet::remove(u64 key) {
    for (auto& g : groups) g.e.erase(std::remove_if(g.e.begin(), g.e.end(), [&](const Entry& e) { return e.key == key; }), g.e.end());
    groups.erase(std::remove_if(groups.begin(), groups.end(), [](const TypeGroup& g) { return g.e.empty(); }), groups.end());
}
Entry& PropSet::add(u64 type, u64 key, const Value& v) {
    remove(key); TypeGroup* g = nullptr; for (auto& x : groups) if (x.type == type) g = &x;
    if (!g) { groups.push_back({ type, {} }); g = &groups.back(); }
    auto it = std::lower_bound(g->e.begin(), g->e.end(), key, [](const Entry& e, u64 k) { return e.key < k; }); // the engine keeps keys sorted by hash
    return *g->e.insert(it, Entry{ key, v });
}

// ---------------------------------------------------------------- compiled materials
template<class F> static void block(Reader& r, size_t minElem, F f) {
    size_t s = r.p; u32 sz = r.U32(); u32 n = r.count(minElem); for (u32 i = 0; i < n; i++) f(i);
    if (r.p != s + sz) throw ParseError("Material block size mismatch.");
}
static u32 bitsBlock(Reader& r) { u32 s = r.U32(); if (s < 4) throw ParseError("Bad bitset."); u32 v = s >= 8 ? r.U32() : 0; if (s > 8) r.skip(s - 8); return v; }
MatData parseMatData(const u8* d, size_t n) {
    Reader r(d, n); MatData m; m.name = r.U64(); m.runtime = r.U64(); r.skip(16); m.domain = r.U32();
    block(r, 16, [&](u32) { u64 a = r.U64(), b = r.U64(); m.props.push_back({ a, b }); });
    m.flagsOff = r.p; m.flags = r.U32(); m.version = r.U32();
    block(r, 32, [&](u32) {
        MatCompiled c; c.begin = r.p;
        block(r, 32, [&](u32) { MatParam p; p.name = r.U64(); p.prop = r.U32(); p.valueType = r.U32(); p.flags = r.U32(); p.scalarOffset = r.U32(); p.preShader = r.U32(); p.nested = r.U32(); c.params.push_back(p); });
        block(r, 56, [&](u32) { MatTex t; t.name = r.U64(); r.skip(24); t.types = bitsBlock(r); r.skip(8); t.index = (int)r.U32(); r.skip(4); c.tex.push_back(t); });
        block(r, 32, [&](u32) { r.skip(32); });           // transforms
        block(r, 8, [&](u32) { r.skip(8); });             // nested materials (handles)
        block(r, 16, [&](u32) { r.skip(16); });           // pre-shaders
        block(r, 12, [&](u32) { c.statics.push_back(r.U64()); r.skip(4); });
        block(r, 16, [&](u32) { r.skip(16); });           // texture params
        block(r, 16, [&](u32) { MatPass p; p.off = r.p; p.type = r.U32(); p.blend = r.U32(); p.crc = r.U64(); c.passes.push_back(p); });
        c.quality = r.U32(); for (int i = 0; i < 6; i++) bitsBlock(r);
        size_t s = r.p; u32 sz = r.U32(); u32 k = r.U32(); r.skip(k); if (r.p != s + sz) throw ParseError("Pre-shader block mismatch.");
        r.skip(16); c.end = r.p; m.comp.push_back(std::move(c));
    });
    m.size = r.p; return m;
}
size_t matDataSize(const u8* d, size_t n) { return parseMatData(d, n).size; }

// ---------------------------------------------------------------- mesh
void Mesh::read(const Bytes& f) {
    Reader r(f); hdr.read(r); size_t base = r.p; res.clear();
    r.U32(); u32 ln = r.U32(); Bytes nb = r.bytes(ln); name.assign(nb.begin(), nb.end());
    version = r.U32(); if (version != 55) throw ParseError("This mesh is version " + std::to_string(version) + ". Only version 55 (The Telltale Definitive Series) is supported.");
    r.skip(17); pre.assign(f.begin() + base, f.begin() + r.p);
    u32 n = r.count(20);
    for (u32 i = 0; i < n; i++) {
        Resource x; x.name = r.U64(); x.type = r.U64(); size_t s = r.p; u32 bs = r.U32(); if (bs < 4 || s + bs > f.size()) throw ParseError("Bad embedded resource size.");
        x.raw.assign(f.begin() + r.p, f.begin() + s + bs);
        if (propType(x.type) == PT::PropSet) { Reader q(f.data(), s + bs, r.p); x.ps.read(q); x.isProp = q.p == s + bs; }
        r.p = s + bs; res.push_back(std::move(x));
    }
    post.assign(f.begin() + r.p, f.end());
    size_t asyncAt = base + hdr.defaultSize + hdr.debugSize; readGeometry(f, r.p, asyncAt);
}
Bytes Mesh::write() const {
    Writer body; body.raw(pre); body.put((u32)res.size());
    for (auto& x : res) { body.put(x.name); body.put(x.type); size_t b = body.beginBlock(); if (x.isProp) x.ps.write(body); else body.raw(x.raw); body.endBlock(b); }
    size_t geo = post.size() - hdr.debugSize - hdr.asyncSize; // default-section remainder
    MetaHeader h = hdr; h.defaultSize = (u32)(body.b.size() + geo);
    Writer w; h.write(w); w.raw(body.b); w.raw(post); return w.b;
}
static float half(u16 h) { int s = h >> 15, e = (h >> 10) & 31, m = h & 1023; float v = e == 0 ? ldexpf((float)m, -24) : e == 31 ? 0 : ldexpf((float)(m | 1024), e - 25); return s ? -v : v; }
static int fmtComps(u32 fmt, const u8* p, float o[4]) { // GFXPlatformFormat -> up to four floats
    auto f32 = [&](int i) { float v; memcpy(&v, p + i * 4, 4); return v; }; auto s16 = [&](int i) { int16_t v; memcpy(&v, p + i * 2, 2); return v; }; auto U16 = [&](int i) { u16 v; memcpy(&v, p + i * 2, 2); return v; };
    switch (fmt) {
    case 1: o[0] = f32(0); return 1; case 2: case 3: case 4: for (u32 i = 0; i < fmt; i++) o[i] = f32(i); return fmt;
    case 5: case 6: { int n = fmt == 5 ? 2 : 4; for (int i = 0; i < n; i++) o[i] = half(U16(i)); return n; }
    case 23: case 25: { int n = fmt == 23 ? 2 : 4; for (int i = 0; i < n; i++) o[i] = std::max(s16(i) / 32767.f, -1.f); return n; }
    case 24: case 26: { int n = fmt == 24 ? 2 : 4; for (int i = 0; i < n; i++) o[i] = U16(i) / 65535.f; return n; }
    case 32: for (int i = 0; i < 4; i++) o[i] = p[i]; return 4;
    case 37: for (int i = 0; i < 4; i++) o[i] = std::max((int8_t)p[i] / 127.f, -1.f); return 4;
    case 38: for (int i = 0; i < 4; i++) o[i] = p[i] / 255.f; return 4;
    } return 0;
}
static u32 fmtSize(u32 f) { switch (f) { case 1: case 5: case 23: case 24: case 32: case 37: case 38: case 41: return 4; case 2: case 6: case 25: case 26: return 8; case 3: return 12; case 4: return 16; } return 0; }
void Mesh::readGeometry(const Bytes& f, size_t at, size_t asyncAt) {
    Reader r(f, at); lods.clear(); verts.clear(); idx.clear(); bones.clear(); matToRes.clear(); hasTangent = hasColor = skinned = colorLayer[0] = colorLayer[1] = false; uvLayers = 0;
    r.skip(5);                       // tool props flag, UV generation type
    r.U32();                         // T3MeshData block size
    auto skipBlock = [&] { size_t s = r.p; u32 n = r.U32(); if (n < 4) throw ParseError("Bad block size."); r.p = s; r.skip(n); };
    { size_t s = r.p; u32 sz = r.U32(); u32 n = r.count(64);
      for (u32 li = 0; li < n; li++) {
          Lod L;
          for (int set = 0; set < 2; set++) {
              size_t b = r.p; u32 bs = r.U32(); u32 c = r.count(64);
              for (u32 k = 0; k < c; k++) {
                  Batch q; r.skip(24); u32 ss = r.U32(); if (ss < 4) throw ParseError("Bad batch."); r.skip(ss - 4); q.usage = r.U32(); q.vmin = r.U32(); q.vmax = r.U32(); q.base = r.U32(); q.start = r.U32(); q.prims = r.U32(); q.count = r.U32();
                  u32 ts = r.U32(); if (ts < 4) throw ParseError("Bad batch."); r.skip(ts - 4); q.material = (int)r.U32(); r.U32(); if (!set) L.batches.push_back(q);
              }
              if (r.p != b + bs) throw ParseError("Batch block mismatch.");
          }
          r.skip(0x5C); r.U32(); u32 nb = r.count(8); for (u32 k = 0; k < nb; k++) L.bones.push_back(r.U64()); lods.push_back(L);
      } if (r.p != s + sz) throw ParseError("LOD block mismatch."); }
    skipBlock();                     // baked textures
    { size_t s = r.p; u32 sz = r.U32(); u32 n = r.count(12); std::vector<u64> h; for (u32 i = 0; i < n; i++) { size_t e = r.p; r.U32(); h.push_back(r.U64()); r.p = e; r.skip((sz - 8) / n); } r.p = s + sz;
      for (u64 x : h) { int k = -1; for (size_t i = 0; i < res.size(); i++) if (res[i].name == x) k = (int)i; matToRes.push_back(k); } }
    skipBlock();                     // material overrides
    { size_t s = r.p; u32 sz = r.U32(); u32 n = r.count(12); for (u32 i = 0; i < n; i++) { size_t e = r.p; bones.push_back(r.U64()); r.p = e; r.skip((sz - 8) / n); } r.p = s + sz; }
    skipBlock();                     // local transforms
    skipBlock();                     // material requirements
    skipBlock();                     // vertex stream mask
    for (float& v : bmin) v = r.F(); for (float& v : bmax) v = r.F(); { u32 s = r.U32(); if (s < 4) throw ParseError("Bad sphere."); r.skip(s - 4); } r.U32();
    float scale[3], wscale[3], off[3]; for (float& v : scale) v = r.F(); for (float& v : wscale) v = r.F(); for (float& v : off) v = r.F();
    r.skip(12); u32 vc = r.U32(), vf = r.U32(); skipBlock(); // lightmap area + key base, counts, effect preload
    float uvs[8][4]; for (auto& u : uvs) { u[0] = u[1] = 1; u[2] = u[3] = 0; }
    { u32 n = r.count(20); for (u32 i = 0; i < n; i++) { u32 l = r.U32(); float t[4]; for (float& v : t) v = r.F(); if (l < 8) memcpy(uvs[l], t, 16); } }
    size_t cpuAt = 0, cpuLen = 0;
    if (vf & 0x10) { r.skip(0x24); size_t s = r.p; u32 bs = r.U32(); cpuLen = r.U32(); cpuAt = r.p; r.p = s; r.skip(bs); }
    if (vc > 50000000) throw ParseError("Implausible vertex count.");
    u32 nstates = r.U32(); if (!nstates) return; r.U32();
    u32 ni = r.U32(), na = r.U32(), nv = r.U32(); if (na > 64 || nv > 64 || ni > 16) throw ParseError("Bad vertex layout.");
    struct A { u32 type, fmt, layer, buf, off; }; struct B { u32 usage, fmt, bind, count, stride; size_t at; };
    std::vector<A> as(na); std::vector<B> bs(ni + nv);
    for (auto& a : as) { a.type = r.U32(); a.fmt = r.U32(); a.layer = r.U32(); a.buf = r.U32(); a.off = r.U32(); }
    size_t p = asyncAt; for (auto& b : bs) { b.usage = r.U32(); b.fmt = r.U32(); b.bind = r.U32(); b.count = r.U32(); b.stride = r.U32(); b.at = p; u64 z = (u64)b.count * b.stride; if (z > f.size() || p + z > f.size()) throw ParseError("Vertex data runs past the end of the file."); p += (size_t)z; }
    if (ni) { auto& b = bs[0]; idx.resize(b.count); for (u32 i = 0; i < b.count; i++) { u32 v = 0; memcpy(&v, &f[b.at + (size_t)i * b.stride], std::min(4u, b.stride)); idx[i] = v; } }
    verts.assign(vc, Vertex{}); for (auto& v : verts) { v.n[1] = 1; v.bw[0] = 1; for (auto& c : v.c) memset(c, 255, 4); }
    if (cpuAt && cpuLen >= (u64)vc * 24) for (u32 i = 0; i < vc; i++) { const u8* q = &f[cpuAt + (size_t)i * 24]; memcpy(verts[i].p, q, 12); memcpy(verts[i].bi, q + 12, 4); }
    for (auto& a : as) {
        if (a.buf >= nv) continue; auto& b = bs[ni + a.buf]; u32 sz = fmtSize(a.fmt); if (!sz || a.off + sz > b.stride) continue;
        if (a.type == 2) hasTangent = true; if (a.type == 6 && a.layer < 4) uvLayers = std::max(uvLayers, (int)a.layer + 1); if (a.type == 5) { hasColor = true; if (a.layer < 2) colorLayer[a.layer] = true; } if (a.type == 4) skinned = true;
        for (u32 i = 0; i < std::min(vc, b.count); i++) {
            const u8* q = &f[b.at + (size_t)i * b.stride + a.off]; Vertex& v = verts[i]; float c[4] = { 0, 0, 0, 1 }; u32 packed; memcpy(&packed, q, 4);
            if (a.type == 0 && a.fmt == 41) { u32 w = packed >> 30; for (int k = 0; k < 3; k++) { float x = ((packed >> (10 * k)) & 1023) / 1023.f; if (wscale[k] != 0) x = x / 4 + w / 4.f; v.p[k] = x * (bmax[k] - bmin[k]) + bmin[k]; } continue; }
            if (a.type == 3 && a.fmt == 41) { // 10-10-10-2 packed weights: descending order, first weight is the remainder
                v.bw[1] = (packed & 1023) / 1023.f / 8 + (packed >> 30) / 8.f; v.bw[2] = ((packed >> 10) & 1023) / 1023.f / 3; v.bw[3] = ((packed >> 20) & 1023) / 1023.f / 4; v.bw[0] = 1 - v.bw[1] - v.bw[2] - v.bw[3]; continue; }
            int n = fmtComps(a.fmt, q, c); if (!n) break;
            switch (a.type) {
            case 0: for (int k = 0; k < 3; k++) v.p[k] = a.fmt == 3 || a.fmt == 4 ? c[k] : c[k] * scale[k] + off[k]; break;
            case 1: if (a.layer == 0) { float l = sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]); if (l > 1e-6f) for (int k = 0; k < 3; k++) v.n[k] = c[k] / l; } break;
            case 2: if (a.layer == 0) memcpy(v.t, c, 16); break;
            case 3: memcpy(v.bw, c, 16); break;
            case 4: memcpy(v.bi, q, 4); break;
            case 5: if (a.layer < 2) for (int k = 0; k < 4; k++) v.c[a.layer][k] = q[k]; break;
            case 6: if (a.layer < 4) { auto* u = uvs[a.layer]; bool raw = a.fmt == 2; for (int k = 0; k < 2; k++) v.uv[a.layer][k] = raw ? c[k] : c[k] * u[k] + u[2 + k]; } break;
            }
        }
    }
    for (u32 i : idx) if (i >= vc) throw ParseError("Index buffer refers to a missing vertex.");
}

// ---------------------------------------------------------------- geometry writer
static bool putComps(u32 fmt, const float* c, u8* p) {
    auto S = [](float v, float k) { return (int)lrintf(std::min(1.f, std::max(-1.f, v)) * k); }; auto U = [](float v, float k) { return (u32)lrintf(std::min(1.f, std::max(0.f, v)) * k); };
    switch (fmt) {
    case 1: case 2: case 3: case 4: memcpy(p, c, fmt * 4); return true;
    case 23: case 25: for (int i = 0; i < (fmt == 23 ? 2 : 4); i++) { int16_t v = (int16_t)S(c[i], 32767); memcpy(p + i * 2, &v, 2); } return true;
    case 24: case 26: for (int i = 0; i < (fmt == 24 ? 2 : 4); i++) { u16 v = (u16)U(c[i], 65535); memcpy(p + i * 2, &v, 2); } return true;
    case 32: for (int i = 0; i < 4; i++) p[i] = (u8)c[i]; return true;
    case 37: for (int i = 0; i < 4; i++) p[i] = (u8)(int8_t)S(c[i], 127); return true;
    case 38: for (int i = 0; i < 4; i++) p[i] = (u8)U(c[i], 255); return true;
    } return false;
}
struct Bound { float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f }; std::vector<const float*> pts;
    void add(const float* p) { for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); } pts.push_back(p); }
    void put(u8* d) const { // 24-byte box, block size, then a small enclosing sphere (Ritter)
        float b[6] = {}, s[4] = {}; if (!pts.empty()) { memcpy(b, lo, 12); memcpy(b + 3, hi, 12); auto dist = [](const float* a, const float* q) { float t = 0; for (int k = 0; k < 3; k++) t += (a[k] - q[k]) * (a[k] - q[k]); return sqrtf(t); }; auto far = [&](const float* a) { const float* r = pts[0]; float m = -1; for (auto* q : pts) { float t = dist(a, q); if (t > m) { m = t; r = q; } } return r; };
            const float *x = far(pts[0]), *y = far(x); for (int k = 0; k < 3; k++) s[k] = (x[k] + y[k]) / 2; s[3] = dist(x, y) / 2; for (auto* q : pts) { float t = dist(s, q); if (t > s[3] * 1.000001f && t > 0) { float nr = (s[3] + t) / 2, f = (nr - s[3]) / t; for (int k = 0; k < 3; k++) s[k] += (q[k] - s[k]) * f; s[3] = nr; } } }
        u32 sz = 20; memcpy(d, b, 24); memcpy(d + 24, &sz, 4); memcpy(d + 28, s, 16); } };
typedef std::array<float, 3> P3; struct P3Hash { size_t operator()(const P3& p) const { u32 h[3]; memcpy(h, p.data(), 12); return h[0] * 73856093u ^ h[1] * 19349663u ^ h[2] * 83492791u; } };
void Mesh::setGeometry(std::vector<Vertex> v, const std::vector<std::vector<u32>>& tris, const std::vector<u64>& nb) {
    if (v.empty()) throw ParseError("The imported model has no triangles."); if (v.size() > 65535) throw ParseError("The model needs " + std::to_string(v.size()) + " vertices after splitting at UV and normal seams. The game's index format allows at most 65,535."); if (skinned && nb.empty()) throw ParseError("No usable bones."); if (nb.size() > 256) throw ParseError("The model uses more than 256 bones.");
    for (auto& t : tris) for (u32 i : t) if (i >= v.size()) throw ParseError("Bad triangle index."); for (auto& q : v) for (float x : q.p) if (!std::isfinite(x)) throw ParseError("The model contains invalid positions.");
    Bytes f = write(); Reader r(f); MetaHeader h; h.read(r); size_t base = r.p, geo = base + pre.size() + 4; r.p = geo; for (size_t i = 0; i < res.size(); i++) { r.skip(16); size_t s = r.p; u32 b = r.U32(); r.p = s; r.skip(b); } geo = r.p; size_t asyncAt = base + h.defaultSize + h.debugSize;
    auto raw = [&](Writer& w, size_t a, size_t b) { w.raw(f.data() + a, b - a); }; auto blockEnd = [&] { size_t s = r.p; u32 n = r.U32(); r.p = s; r.skip(n); return r.p; };

    // ---- what the existing batches tell us about each material
    struct Info { bool shadow = false, seen = false; u32 flags = 0; Bytes tix; }; std::vector<Info> info(matToRes.size()); if (tris.size() != info.size()) throw ParseError("Material count mismatch."); bool adjacency = false; Bytes anyTix;
    r.skip(5); size_t dataBlock = r.p; r.U32(); size_t lodAt = r.p; r.U32(); u32 nl = r.U32(); if (!nl) throw ParseError("This mesh has no LODs to replace."); size_t lodTail = 0; Bytes lodFixed;
    for (u32 li = 0; li < nl; li++) { for (int set = 0; set < 2; set++) { r.U32(); u32 c = r.U32(); for (u32 k = 0; k < c; k++) { r.skip(24); u32 s = r.U32(); r.skip(s - 4); u32 use = r.U32(); r.skip(24); size_t ta = r.p; u32 ts = r.U32(); r.p = ta; Bytes tx = r.bytes(ts); u32 m = r.U32(), ad = r.U32(); if (ad) adjacency = true; if (anyTix.empty()) anyTix = tx; if (m < info.size()) { auto& I = info[m]; if (set) I.shadow = true; if (!I.seen) { I.seen = true; I.flags = use & ~3u; if (!skinned) I.flags = use; I.tix = tx; } } } }
        if (!li) lodFixed = r.bytes(0x5C); else r.skip(0x5C); blockEnd(); }
    size_t lodEnd = r.p, texEnd = blockEnd(), matAt = texEnd, matEnd = blockEnd(), ovrEnd = blockEnd(), boneAt = ovrEnd, boneEnd = blockEnd(); blockEnd(); blockEnd(); size_t strmEnd = blockEnd(); (void)lodTail; (void)boneAt;
    // bounds .. vertex count .. preload
    size_t boundAt = strmEnd; r.skip(24); { u32 s = r.U32(); if (s != 20) throw ParseError("Unexpected bounds layout."); r.skip(16); } r.U32(); size_t scaleAt = r.p; r.skip(36 + 12); size_t vcAt = r.p; r.U32(); u32 vf = r.U32(); size_t preEnd = blockEnd(); if (vf & 0x10) throw ParseError("This mesh uses CPU skinning data, which import does not support yet.");
    u32 ntc = r.count(20); size_t tcAt = r.p; r.skip((size_t)ntc * 20); size_t vsAt = r.p; r.U32(); r.U32(); u32 ni = r.U32(), na = r.U32(), nv = r.U32(); if (!ni || ni > 2 || na > 64 || nv > 64) throw ParseError("This mesh's vertex layout is not supported for import.");
    struct A { u32 type, fmt, layer, buf, off; }; struct B { u32 usage, fmt, bind, count, stride; }; std::vector<A> as(na); std::vector<B> bs(ni + nv); for (auto& a : as) { a.type = r.U32(); a.fmt = r.U32(); a.layer = r.U32(); a.buf = r.U32(); a.off = r.U32(); } for (auto& b : bs) { b.usage = r.U32(); b.fmt = r.U32(); b.bind = r.U32(); b.count = r.U32(); b.stride = r.U32(); } size_t vsEnd = r.p; if (vsEnd != asyncAt - h.debugSize) throw ParseError("This mesh's vertex layout is not supported for import."); for (u32 i = 0; i < ni; i++) if (bs[i].stride != 2) throw ParseError("This mesh's index format is not supported for import.");

    // ---- vertices: clean weights, note which ones follow a single bone
    std::vector<char> single(v.size(), 1); std::vector<u32> packedW(v.size(), 0);
    if (skinned) for (size_t i = 0; i < v.size(); i++) { auto& q = v[i]; int o[4] = { 0, 1, 2, 3 }; for (float& w : q.bw) if (!(w > 0)) w = 0; std::stable_sort(o, o + 4, [&](int a, int b) { return q.bw[a] > q.bw[b]; }); float w[4], s = 0; u8 b[4]; for (int k = 0; k < 4; k++) { w[k] = q.bw[o[k]]; b[k] = q.bi[o[k]]; s += w[k]; } if (s <= 0) throw ParseError("A vertex has no bone weight."); for (float& x : w) x /= s;
        float e = w[1] * 8; u32 hi = std::min(3u, (u32)e), lo = (u32)lrintf(std::min(1.f, e - hi) * 1023), w2 = (u32)lrintf(std::min(1.f, w[2] * 3) * 1023), w3 = (u32)lrintf(std::min(1.f, w[3] * 4) * 1023); packedW[i] = lo | w2 << 10 | w3 << 20 | hi << 30; single[i] = packedW[i] == 0; for (int k = 0; k < 4; k++) { if (k && w[k] < .0005f) { w[k] = 0; b[k] = 0; } q.bw[k] = w[k]; q.bi[k] = b[k]; if (b[k] >= nb.size()) throw ParseError("Bad bone index."); } }
    std::unordered_map<P3, int, P3Hash> at; std::vector<int> pid(v.size()); std::vector<P3> smooth; for (size_t i = 0; i < v.size(); i++) { P3 k{ v[i].p[0] + 0.f, v[i].p[1] + 0.f, v[i].p[2] + 0.f }; auto it = at.emplace(k, (int)smooth.size()); if (it.second) smooth.push_back({ 0, 0, 0 }); pid[i] = it.first->second; for (int c = 0; c < 3; c++) smooth[pid[i]][c] += v[i].n[c]; }
    for (auto& n : smooth) { float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l > 1e-6f) for (float& c : n) c /= l; else n = { 0, 1, 0 }; }

    // ---- batches
    struct Bt { u32 use, mat; std::vector<u32> t; bool shadow; Bytes tix; }; std::vector<Bt> bt;
    for (size_t m = 0; m < tris.size(); m++) { std::vector<u32> part[2]; for (size_t t = 0; t + 2 < tris[m].size(); t += 3) { u32 a = tris[m][t], b = tris[m][t + 1], c = tris[m][t + 2]; if (a == b || b == c || a == c) continue; auto& p = part[skinned && single[a] && single[b] && single[c]]; p.push_back(a); p.push_back(b); p.push_back(c); }
        for (int s = 0; s < 2; s++) if (!part[s].empty()) bt.push_back({ skinned ? (info[m].flags | (s ? 3u : 1u)) : info[m].flags, (u32)m, part[s], info[m].seen ? info[m].shadow : true, info[m].seen ? info[m].tix : anyTix }); }
    if (bt.empty()) throw ParseError("The imported model has no triangles."); std::vector<u32> ib[2]; std::vector<u32> adj; u32 total = 0; for (auto& b : bt) total += (u32)b.t.size();
    Writer sets[2]; u32 prims = 0, nbatch = 0; bool own = ni == 2;
    for (int set = 0; set < 2; set++) { Writer& w = sets[set]; size_t blk = w.beginBlock(); u32 cnt = 0; for (auto& b : bt) cnt += !set || b.shadow; w.put(cnt); u32 defStart = 0;
        for (auto& b : bt) { u32 ds = defStart; defStart += (u32)b.t.size(); if (set && !b.shadow) continue; auto& I = ib[set && own]; u32 start = set && !own ? ds : (u32)I.size(); if (!(set && !own)) I.insert(I.end(), b.t.begin(), b.t.end()); Bound bo; u32 mn = ~0u, mx = 0; std::vector<char> got(v.size(), 0); for (u32 i : b.t) { mn = std::min(mn, i); mx = std::max(mx, i); if (!got[i]) { got[i] = 1; bo.add(v[i].p); } } u8 bb[44]; bo.put(bb); w.raw(bb, 44); w.put(b.use); w.put(mn); w.put(mx); w.put(0u); w.put(start); w.put((u32)b.t.size() / 3); w.put((u32)b.t.size()); w.raw(b.tix); w.put(b.mat); w.put(adjacency && !set ? total + ds * 2 : 0u); prims += (u32)b.t.size() / 3; nbatch++; } w.endBlock(blk); }
    if (adjacency) { // v0, far vertex over edge 01, v1, far vertex over 12, v2, far vertex over 20. Neighbours are matched by position across the whole mesh; open edges repeat the triangle's own opposite vertex.
        std::unordered_map<u64, std::vector<std::pair<const u32*, u32>>> ed; auto key = [&](u32 x, u32 y) { return (u64)(u32)pid[x] << 32 | (u32)pid[y]; };
        for (auto& b : bt) for (size_t t = 0; t < b.t.size(); t += 3) for (int e = 0; e < 3; e++) ed[key(b.t[t + e], b.t[t + (e + 1) % 3])].push_back({ &b.t[t], b.t[t + (e + 2) % 3] });
        for (auto& b : bt) for (size_t t = 0; t < b.t.size(); t += 3) for (int e = 0; e < 3; e++) { u32 x = b.t[t + e], y = b.t[t + (e + 1) % 3], opp = b.t[t + (e + 2) % 3]; auto it = ed.find(key(y, x)); if (it != ed.end()) for (auto& q : it->second) if (q.first != &b.t[t]) { opp = q.second; break; } adj.push_back(x); adj.push_back(opp); }
        ib[0].insert(ib[0].end(), adj.begin(), adj.end()); }

    // ---- assemble the default section
    Bound all; for (auto& q : v) all.add(q.p); u8 allB[44]; all.put(allB); u32 vc = (u32)v.size(); Writer w; w.raw(f.data() + geo, 5); size_t dbAt = w.b.size(); w.put(0u);
    { size_t blk = w.beginBlock(); w.put(1u); w.raw(sets[0].b); w.raw(sets[1].b); Bytes L = lodFixed; memcpy(&L[8], allB, 44); memcpy(&L[60], &prims, 4); memcpy(&L[64], &nbatch, 4); u32 z = 0; memcpy(&L[68], &z, 4); memcpy(&L[72], &vc, 4); w.raw(L); size_t bb = w.beginBlock(); w.put((u32)nb.size()); for (u64 b : nb) w.put(b); w.endBlock(bb); w.endBlock(blk); }
    raw(w, lodEnd, texEnd); { Bytes m(f.begin() + matAt, f.begin() + matEnd); size_t n = matToRes.size(); if (n && m.size() == 8 + n * 76) for (size_t i = 0; i < n; i++) { Bound b; for (u32 t : tris[i]) b.add(v[t].p); b.put(&m[8 + i * 76 + 28]); } w.raw(m); }
    raw(w, matEnd, ovrEnd);
    { size_t blk = w.beginBlock(); w.put((u32)nb.size()); std::vector<Bound> bb(nb.size()); for (auto& q : v) if (skinned) for (int k = 0; k < 4; k++) if (q.bw[k] > 0) bb[q.bi[k]].add(q.p); for (size_t i = 0; i < nb.size(); i++) { w.put(nb[i]); u8 d[44]; bb[i].put(d); w.raw(d, 44); w.put((u32)bb[i].pts.size()); } w.endBlock(blk); if (nb.empty() && boneEnd - ovrEnd != 8) throw ParseError("Bone table mismatch."); }
    raw(w, boneEnd, strmEnd); w.raw(allB, 44); raw(w, boundAt + 44, scaleAt);
    float scale[3], ws[3], off[3], nscale[3]; memcpy(scale, &f[scaleAt], 12); memcpy(ws, &f[scaleAt + 12], 12); memcpy(off, &f[scaleAt + 24], 12); float ext[3]; for (int k = 0; k < 3; k++) { ext[k] = all.hi[k] - all.lo[k]; float oe = bmax[k] - bmin[k], q = oe > 1e-9f ? ext[k] / oe : 0; nscale[k] = q ? scale[k] * q : ext[k]; ws[k] *= q ? q : 1; }
    w.raw((u8*)nscale, 12); w.raw((u8*)ws, 12); w.raw((u8*)all.lo, 12); raw(w, scaleAt + 36, vcAt); w.put(vc); raw(w, vcAt + 4, preEnd);
    // UV layers stored in a compact format get a new range; others are plain floats
    float uvr[4][4]; bool compact[4] = {}; for (auto& a : as) if (a.type == 6 && a.layer < 4 && a.fmt != 2) compact[a.layer] = true; std::vector<std::pair<u32, std::array<float, 4>>> tc; for (u32 i = 0; i < ntc; i++) { u32 l; std::array<float, 4> t; memcpy(&l, &f[tcAt + i * 20], 4); memcpy(t.data(), &f[tcAt + i * 20 + 4], 16); tc.push_back({ l, t }); }
    for (u32 l = 0; l < 4; l++) { uvr[l][0] = uvr[l][1] = 1; uvr[l][2] = uvr[l][3] = 0; if (!compact[l]) continue; for (int k = 0; k < 2; k++) { float lo = 1e30f, hi = -1e30f; for (auto& q : v) { lo = std::min(lo, q.uv[l][k]); hi = std::max(hi, q.uv[l][k]); } uvr[l][k] = std::max(hi - lo, 1e-6f); uvr[l][2 + k] = lo; } bool found = false; for (auto& t : tc) if (t.first == l) { memcpy(t.second.data(), uvr[l], 16); found = true; } if (!found) { std::array<float, 4> t; memcpy(t.data(), uvr[l], 16); tc.push_back({ l, t }); } }
    w.put((u32)tc.size()); for (auto& t : tc) { w.put(t.first); w.raw((u8*)t.second.data(), 16); }
    raw(w, vsAt, vsAt + 8); w.put(ni); w.put(na); w.put(nv); for (auto& a : as) { w.put(a.type); w.put(a.fmt); w.put(a.layer); w.put(a.buf); w.put(a.off); } for (u32 i = 0; i < ni; i++) bs[i].count = (u32)ib[i].size(); for (u32 i = 0; i < nv; i++) bs[ni + i].count = vc; for (auto& b : bs) { w.put(b.usage); w.put(b.fmt); w.put(b.bind); w.put(b.count); w.put(b.stride); }
    { u32 old; memcpy(&old, &f[dataBlock], 4); u32 now = (u32)(old + w.b.size() - (vsEnd - geo)); memcpy(&w.b[dbAt], &now, 4); }

    // ---- vertex streams
    size_t asyncStart = w.b.size(); if (h.debugSize) raw(w, asyncAt - h.debugSize, asyncAt), asyncStart = w.b.size(); for (u32 i = 0; i < ni; i++) for (u32 x : ib[i]) w.put((u16)x);
    for (u32 bi = 0; bi < nv; bi++) { auto& b = bs[ni + bi]; Bytes d((size_t)vc * b.stride, 0); for (auto& a : as) if (a.buf == bi) { u32 sz = fmtSize(a.fmt); if (!sz || a.off + sz > b.stride) throw ParseError("This mesh stores vertices in a format import cannot write (format " + std::to_string(a.fmt) + ").");
            for (u32 i = 0; i < vc; i++) { const Vertex& q = v[i]; u8* p = &d[(size_t)i * b.stride + a.off]; float c[4] = { 0, 0, 0, 0 }; bool ok = true;
                switch (a.type) {
                case 0: if (a.fmt == 3 || a.fmt == 4) memcpy(c, q.p, 12); else for (int k = 0; k < 3; k++) c[k] = ext[k] > 0 ? (q.p[k] - all.lo[k]) / ext[k] : 0;
                    if (a.fmt == 41) { u32 x = 0; for (int k = 0; k < 3; k++) { float s = c[k]; if (ws[k] != 0) { s *= 4; u32 hi = std::min(3u, (u32)s); s -= hi; x |= hi << 30; } x |= (u32)lrintf(std::min(1.f, std::max(0.f, s)) * 1023) << (10 * k); } memcpy(p, &x, 4); continue; } break;
                case 1: memcpy(c, a.layer ? smooth[pid[i]].data() : q.n, 12); break; case 2: memcpy(c, q.t, 12); c[3] = q.t[3] < 0 ? -1.f : 1.f; break;
                case 3: if (a.fmt == 41) { memcpy(p, &packedW[i], 4); continue; } memcpy(c, q.bw, 16); break; case 4: if (a.fmt != 32) ok = false; for (int k = 0; k < 4; k++) c[k] = q.bi[k]; break;
                case 5: for (int k = 0; k < 4; k++) c[k] = q.c[std::min(a.layer, 1u)][k] / 255.f; if (a.fmt == 32) for (float& x : c) x *= 255; break;
                case 6: { u32 l = std::min(a.layer, 3u); for (int k = 0; k < 2; k++) c[k] = compact[l] ? (q.uv[l][k] - uvr[l][2 + k]) / uvr[l][k] : q.uv[l][k]; break; }
                default: ok = false; }
                if (!ok || !putComps(a.fmt, c, p)) throw ParseError("This mesh stores vertices in a format import cannot write (type " + std::to_string(a.type) + ", format " + std::to_string(a.fmt) + ")."); } } w.raw(d); }
    Mesh next; next.hdr = hdr; next.pre = pre; next.res = res; next.post = std::move(w.b); next.hdr.asyncSize = (u32)(next.post.size() - asyncStart); Bytes out = next.write(); Mesh chk; chk.read(out); if (chk.write() != out || chk.verts.size() != v.size()) throw ParseError("The rebuilt mesh failed its self-check."); *this = std::move(chk);
}

// ---------------------------------------------------------------- skeleton
void Skeleton::read(const Bytes& f) {
    file = f; j.clear(); Reader r(file); MetaHeader h; h.read(r); r.U32(); u32 n = r.count(0xB0);
    for (u32 i = 0; i < n; i++) {
        Joint x; x.off = r.p; x.name = r.U64(); x.parentName = r.U64(); x.parent = (int)r.U32(); x.mirrorName = r.U64(); x.mirror = (int)r.U32();
        if (x.parent >= (int)n || x.parent == (int)i) x.parent = -1;
        for (float& v : x.pos) v = r.F(); for (float& v : x.rot) v = r.F(); u32 b = r.U32(); if (b != 32) throw ParseError("Unexpected skeleton layout."); r.skip(28);
        x.scaleOff = r.p; for (float& v : x.gscale) v = r.F(); for (float& v : x.lscale) v = r.F(); for (float& v : x.ascale) v = r.F();
        size_t s = r.p; u32 bs = r.U32(); u32 c = r.count(12); for (u32 k = 0; k < c; k++) { u64 q = r.U64(); float w = r.F(); x.groups.push_back({ q, w }); } if (r.p != s + bs) throw ParseError("Unexpected skeleton layout.");
        s = r.p; bs = r.U32(); if (bs < 4 + 28) throw ParseError("Unexpected skeleton layout."); r.p = s; r.skip(bs); x.rangeOff = r.p - 24; memcpy(x.range, &file[x.rangeOff], 24); x.flags = r.U32();
        j.push_back(x);
    }
}
Bytes Skeleton::write() const {
    Bytes b = file; for (auto& x : j) { memcpy(&b[x.off + 32], x.pos, 12); memcpy(&b[x.off + 44], x.rot, 16); memcpy(&b[x.scaleOff], x.gscale, 36); memcpy(&b[x.rangeOff], x.range, 24); } return b;
}

void PropFile::read(const Bytes& f) { Reader r(f); hdr.read(r); ps.read(r); trailing.assign(f.begin() + r.p, f.end()); }
Bytes PropFile::write() const { Writer b; ps.write(b); MetaHeader h = hdr; h.defaultSize = (u32)(b.b.size() + trailing.size()) - h.debugSize - h.asyncSize; Writer w; h.write(w); w.raw(b.b); w.raw(trailing); return w.b; }

// ---------------------------------------------------------------- textures
const char* surfaceFormatName(u32 f) {
    switch (f) { case 0: return "ARGB8"; case 10: return "RGBA8"; case 16: return "A8"; case 17: return "L8"; case 64: return "BC1"; case 65: return "BC2"; case 66: return "BC3"; case 67: return "BC4"; case 68: return "BC5"; case 70: return "BC6H"; case 71: return "BC7"; } return "?";
}
void Texture::read(Bytes f) {
    file = std::move(f); regions.clear(); Reader r(file); MetaHeader h; h.read(r); size_t base = r.p;
    u32 ver = r.U32(); if (ver != 9) throw ParseError("This texture is version " + std::to_string(ver) + ". Only version 9 (The Telltale Definitive Series) is supported.");
    r.skip(16); r.U32(); u32 l = r.U32(); Bytes nb = r.bytes(l); name.assign(nb.begin(), nb.end()); r.U32(); l = r.U32(); r.skip(l); r.F();
    if (r.U8() == '1') { size_t s = r.p; u32 bs = r.U32(); r.p = s; r.skip(bs); }
    mips = r.U32(); w = r.U32(); this->h = r.U32(); u32 depth = r.U32(); u32 arr = r.U32(); (void)depth; format = r.U32(); layout = r.U32(); gamma = r.U32(); r.U32(); r.U32(); type = r.U32();
    { size_t s = r.p; u32 bs = r.U32(); if (bs >= 8) { r.need(4); memcpy(swizzle, r.d + r.p, 4); } r.p = s; r.skip(bs); } r.skip(12); alphaMode = r.U32(); r.skip(4 + 16);
    for (int i = 0; i < 2; i++) { size_t s = r.p; u32 bs = r.U32(); if (bs < 8) throw ParseError("Bad texture header."); r.p = s; r.skip(bs); } // frame names, toon regions
    u32 rc = r.U32(); r.skip(8); if (rc > 100000) throw ParseError("Bad texture region count."); if (w > 16384 || this->h > 16384 || !w || !this->h) throw ParseError("Bad texture size.");
    u64 tot = 0; for (u32 i = 0; i < rc; i++) { Region g; g.face = r.U32(); g.mip = r.U32(); g.mipCount = r.U32(); g.size = r.U32(); g.pitch = r.U32(); g.slice = r.U32(); tot += g.size; regions.push_back(g); }
    if (tot > file.size()) throw ParseError("Texture data is incomplete."); size_t o = file.size() - (size_t)tot; (void)base; (void)arr; for (auto& g : regions) { g.off = o; o += g.size; }
    faces = layout == 1 ? 6 : 1;
}
bool ddsRead(const Bytes& f, Texture& t) {
    if (f.size() < 128 || memcmp(f.data(), "DDS ", 4)) return false; auto u = [&](size_t o) { u32 v; memcpy(&v, &f[o], 4); return v; };
    t.h = u(12); t.w = u(16); t.mips = std::max(1u, u(28)); u32 cc = u(84); size_t o = 128; if (!t.w || !t.h || t.w > 16384 || t.h > 16384) return false; t.gamma = 0;
    if (cc == 0x30315844) { if (f.size() < 148) return false; u32 x = u(128); o = 148; switch (x) { case 71: t.format = 64; break; case 72: t.format = 64; t.gamma = 1; break; case 74: t.format = 65; break; case 77: t.format = 66; break; case 78: t.format = 66; t.gamma = 1; break; case 80: t.format = 67; break; case 83: t.format = 68; break; case 95: t.format = 70; break; case 98: t.format = 71; break; case 99: t.format = 71; t.gamma = 1; break; case 28: t.format = 10; break; case 87: t.format = 0; break; case 65: t.format = 16; break; case 61: t.format = 17; break; default: return false; } }
    else if (cc == 0x31545844) t.format = 64; else if (cc == 0x33545844) t.format = 65; else if (cc == 0x35545844) t.format = 66; else if (cc == 0x31495441 || cc == 0x55344342) t.format = 67; else if (cc == 0x32495441 || cc == 0x55354342) t.format = 68;
    else if (!cc && u(88) == 32) t.format = u(92) == 0xff ? 10 : 0; else if (!cc && u(88) == 8) t.format = u(80) & 2 ? 16 : 17; else return false;
    t.file = f; bool bc = t.format >= 64; u32 bsz = t.format == 64 || t.format == 67 ? 8 : 16; t.mips = std::min(t.mips, 15u);
    for (u32 m = 0; m < t.mips; m++) { u32 w = std::max(1u, t.w >> m), h = std::max(1u, t.h >> m); u32 s = bc ? ((w + 3) / 4) * ((h + 3) / 4) * bsz : w * h * (t.format == 16 || t.format == 17 ? 1 : 4); if (o + s > f.size()) break; Texture::Region g{}; g.mip = m; g.size = s; g.off = o; t.regions.push_back(g); o += s; }
    return !t.regions.empty();
}
