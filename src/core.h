// Core file-format library: MetaStream container, PropertySet, D3DMesh v55, Skeleton, D3DTX v9.
// Everything that is not understood is kept as raw bytes so an unedited file saves back byte-identical.
#pragma once
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>
#include <filesystem>
#include <functional>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef std::vector<u8> Bytes;
namespace fs = std::filesystem;

struct ParseError : std::runtime_error { using std::runtime_error::runtime_error; };

struct Reader {
    const u8* d; size_t n, p;
    Reader(const u8* d, size_t n, size_t p = 0) : d(d), n(n), p(p) {}
    Reader(const Bytes& b, size_t p = 0) : d(b.data()), n(b.size()), p(p) {}
    void need(size_t k) const { if (p > n || k > n - p) throw ParseError("Unexpected end of data at offset " + std::to_string(p)); }
    template<class T> T get() { need(sizeof(T)); T v; memcpy(&v, d + p, sizeof v); p += sizeof v; return v; }
    u32 U32() { return get<u32>(); } u64 U64() { return get<u64>(); } float F() { return get<float>(); } u8 U8() { return get<u8>(); }
    void skip(size_t k) { need(k); p += k; }
    Bytes bytes(size_t k) { need(k); Bytes b(d + p, d + p + k); p += k; return b; }
    // element counts are checked against what could possibly fit, so corrupt files fail instead of exhausting memory
    u32 count(size_t minElem) { u32 c = U32(); if (minElem && c > (n - p) / minElem) throw ParseError("Implausible element count at offset " + std::to_string(p)); return c; }
};
struct Writer {
    Bytes b;
    template<class T> void put(const T& v) { auto q = (const u8*)&v; b.insert(b.end(), q, q + sizeof v); }
    void raw(const Bytes& x) { b.insert(b.end(), x.begin(), x.end()); }
    void raw(const u8* x, size_t n) { b.insert(b.end(), x, x + n); }
    size_t beginBlock() { size_t at = b.size(); put<u32>(0); return at; }
    void endBlock(size_t at) { u32 s = (u32)(b.size() - at); memcpy(&b[at], &s, 4); }
};

// ---- names -----------------------------------------------------------------
u64 crc64(const char* s, u64 seed = 0);
inline u64 crc64(const std::string& s) { return crc64(s.c_str()); }
void addName(const std::string& s);
bool loadEmbeddedNames();
int  loadNamesFile(const fs::path& p);
const std::string* findName(u64 h);
std::string nameOf(u64 h);                 // name, or 16-digit hex when unknown
std::string hex64(u64 h);
u64 symbolFromText(const std::string& s);  // accepts a name or a 16-digit hex hash
const char* slotLabel(u64 h);              // descriptive label for a key whose real name is unknown

Bytes readFile(const fs::path& p);
void writeFile(const fs::path& p, const Bytes& b); // writes to a temp file first, then swaps it in
std::string lower(std::string s);

// ---- MetaStream header ------------------------------------------------------
struct MetaHeader {
    u32 magic = 0, defaultSize = 0, debugSize = 0, asyncSize = 0;
    std::vector<std::pair<u64, u32>> classes;
    void read(Reader& r); void write(Writer& w) const;
};

// ---- property sets -----------------------------------------------------------
enum class PT { Float, Int, Bool, Vec2, Vec3, Vec4, Quat, Color, Transform, BBox, Sphere, Range, Rect, Symbol, Handle, String, Enum,
                Enlighten, MatData, PropSet, StringArray, SymbolArray, IntArray, FloatArray, BoolArray, Location, AnimOrChore, StringMap, SymbolMap, IntMap, MeshEnlighten, EnlSystem, EnlPrim, Unknown };
PT propType(u64 typeHash);
struct PropSet;
struct Value {
    Bytes raw; std::shared_ptr<PropSet> sub;
    Value() {} Value(const Value&); Value& operator=(const Value&); Value(Value&&) = default; Value& operator=(Value&&) = default;
    template<class T> T at(size_t o = 0) const { T v{}; if (o + sizeof v <= raw.size()) memcpy(&v, raw.data() + o, sizeof v); return v; }
    template<class T> void set(const T& v, size_t o = 0) { if (raw.size() < o + sizeof v) raw.resize(o + sizeof v); memcpy(raw.data() + o, &v, sizeof v); }
    std::string str() const; void setStr(const std::string& s);
};
struct Entry { u64 key; Value v; };
struct TypeGroup { u64 type; std::vector<Entry> e; };
struct PropSet {
    u32 version = 2, flags = 0;
    std::vector<u64> parents;
    std::vector<TypeGroup> groups;
    Bytes tail;            // undecoded remainder (starts at a type we do not know)
    u32 tailGroups = 0;    // how many type groups live in the tail
    u64 tailType = 0;
    std::shared_ptr<PropSet> embedded;
    void read(Reader& r, int depth = 0); void write(Writer& w) const;
    Entry* find(u64 key, u64* type = nullptr);
    const Entry* find(u64 key, u64* type = nullptr) const { return const_cast<PropSet*>(this)->find(key, type); }
    void remove(u64 key);
    Entry& add(u64 type, u64 key, const Value& v); // replaces an existing key
    size_t count() const { size_t n = 0; for (auto& g : groups) n += g.e.size(); return n; }
};
Value defaultValue(PT t);
struct Location { std::string agent; u64 node = 0; float q[4] = { 0, 0, 0, 1 }, p[3] = {}; bool read(const Value& v); void write(Value& v) const; };
size_t matDataSize(const u8* d, size_t n);

// read-only view of a compiled material, with offsets for the few fields that are safe to patch in place
struct MatParam { u64 name; u32 prop, valueType, flags, scalarOffset, preShader, nested; bool live() const { return scalarOffset != 0xffffffffu || preShader != 0xffffffffu; } };
struct MatTex { u64 name; u32 types; int index; };
struct MatPass { u32 type, blend; u64 crc; size_t off; };
struct MatCompiled { std::vector<MatParam> params; std::vector<MatTex> tex; std::vector<u64> statics; std::vector<MatPass> passes; u32 quality; size_t begin, end; };
struct MatData { u64 name = 0, runtime = 0; u32 domain = 0, flags = 0, version = 0; size_t flagsOff = 0; std::vector<std::pair<u64, u64>> props; std::vector<MatCompiled> comp; size_t size = 0; };
MatData parseMatData(const u8* d, size_t n);

// ---- meshes ------------------------------------------------------------------
struct Resource { u64 name, type; PropSet ps; Bytes raw; bool isProp = false; };
struct Batch { u32 usage, vmin, vmax, base, start, prims, count; int material; };
struct Lod { std::vector<Batch> batches; std::vector<u64> bones; };
struct Vertex { float p[3], n[3], t[4], uv[4][2]; u8 c[2][4]; u8 bi[4]; float bw[4]; };
struct Mesh {
    MetaHeader hdr; std::string name; u32 version = 0;
    Bytes pre, post;                    // bytes before/after the resource list, verbatim
    std::vector<Resource> res;
    std::vector<Lod> lods; std::vector<int> matToRes; std::vector<u64> bones;
    std::vector<Vertex> verts; std::vector<u32> idx;
    bool hasTangent = false, hasColor = false, skinned = false; int uvLayers = 0; bool colorLayer[2] = {};
    float bmin[3], bmax[3];
    void read(const Bytes& f); Bytes write() const;
    // Replaces all geometry. tris[m] lists the triangles of material m; v[].bi indexes newBones.
    // Batches, adjacency, bounds, bone table and vertex streams are rebuilt in the layout the mesh already uses.
    void setGeometry(std::vector<Vertex> v, const std::vector<std::vector<u32>>& tris, const std::vector<u64>& newBones);
private: void readGeometry(const Bytes& f, size_t at, size_t asyncAt);
};

// ---- skeletons -----------------------------------------------------------------
struct Joint { u64 name, parentName, mirrorName; int parent, mirror; float pos[3], rot[4]; float gscale[3], lscale[3], ascale[3]; float range[6]; u32 flags;
               size_t off, scaleOff, rangeOff; std::vector<std::pair<u64, float>> groups; };
struct Skeleton { Bytes file; std::vector<Joint> j; void read(const Bytes& f); Bytes write() const; };

// ---- standalone .prop ------------------------------------------------------------
struct PropFile { MetaHeader hdr; PropSet ps; Bytes trailing; void read(const Bytes& f); Bytes write() const; };

// ---- textures --------------------------------------------------------------------
struct Texture { std::string name; u32 w = 0, h = 0, format = 0, layout = 0, gamma = 0, type = 0, mips = 0, faces = 1, alphaMode = 0; u8 swizzle[4] = { 0, 1, 2, 3 };
    struct Region { u32 face, mip, mipCount, size, pitch, slice; size_t off; }; std::vector<Region> regions; Bytes file;
    void read(Bytes f); };
const char* surfaceFormatName(u32 f);
bool ddsRead(const Bytes& f, Texture& t);
