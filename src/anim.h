// Animations (.anm), chores (.chore) and phoneme tables (.ptable). Anything not understood is kept as raw bytes.
#pragma once
#include "core.h"
struct AnimKey { float t = 0; bool lerp = true; u32 tan = 2; Bytes v; };      // v is the value exactly as stored
struct PoseKey { float t = 0; float v[4] = {}; };                             // xyz or xyzw
struct PoseTrack { u64 bone = 0; std::vector<PoseKey> pos, rot; };            // pos is in units of the bone's rest length
enum class VT { Float, Int, Bool, Symbol, Vec2, Vec3, Vec4, Quat, Color, Transform, Handle, String, Other, None };
struct AnimValue {
    enum Form { Keys, Pose, Raw } form = Raw; u64 type = 0, name = 0; u32 flags = 0; u16 version = 0; VT vt = VT::None;
    u64 inName = 0; u32 inFlags = 0; Bytes mn, mx; std::vector<AnimKey> keys;                              // Keys
    Bytes raw; std::vector<PoseTrack> tracks; bool edited = false; std::vector<std::pair<u32, bool>> order; // Pose: raw is written until the tracks are edited
    float num(const Bytes& b) const; float at(float t, float def) const;                                   // float curves
    u64 handle(const AnimKey& k) const;
};
struct Anim {
    u32 version = 5, flags = 0; u64 name = 0; float length = 0, additive = 0; Bytes toolProps;
    std::vector<AnimValue> values; u32 bufSize = 0; Bytes rest; u32 restCount = 0; std::vector<u64> restTypes; std::vector<std::pair<u64, u32>> typeInfo; u16 noNames = 0; // rest: undecoded remainder
    bool partial() const { return !rest.empty(); }
    void read(Reader& r); void write(Writer& w) const;
    AnimValue* find(u64 name); const AnimValue* find(u64 n) const { return const_cast<Anim*>(this)->find(n); }
};
struct AnimFile { MetaHeader hdr; Anim a; Bytes trailing; void read(const Bytes& f); Bytes write() const; };
// one joint of a sampled pose, parent-relative
struct JointPose { bool hasPos = false, hasRot = false; float pos[3] = {}, rot[4] = { 0, 0, 0, 1 }; };
void sampleAnim(const Anim& a, float t, const std::vector<Joint>& j, std::vector<JointPose>& out);
std::vector<u64> animBones(const Anim& a); std::vector<float> animTimes(const Anim& a, u64 bone = 0); // bone 0: every key time
// Editing. pos/rot are parent-relative joint values; the matching track is created when it is missing.
void setPoseKey(Anim& a, const Joint& j, float t, const float* pos, const float* rot);
int removePoseKeys(Anim& a, u64 bone, float t); void movePoseKeys(Anim& a, float from, float to); void retime(Anim& a, float length);

struct PropBlock { PropSet ps; Bytes raw; bool ok = false; void read(Reader& r); void write(Writer& w) const; };
struct ChoreBlock { float start = 0, end = 0, scale = 1; bool loop = false; };
struct ChoreRes {
    u32 version = 2; u64 name = 0; float length = 0; int priority = 1; u32 flags = 0; std::string group; u64 object = 0, objType = 0; bool hasType = true; Anim control; std::vector<ChoreBlock> blocks;
    bool noPose = false, embedded = false, enabled = true, isAgent = false, view[4] = { true, true, false, false }; PropBlock props; Bytes include, aa, embed;
};
struct ChoreAgent { std::string name; u32 flags = 0; std::vector<int> res; bool attach = false; std::string attachTo, attachNode; float pos[3] = {}, quat[4] = { 0, 0, 0, 1 }; bool keepWorld = true, leaveAttached = false; Bytes binding, rule; };
struct Chore {
    MetaHeader hdr; std::string name, scene; u32 flags = 0; float length = 0; PropBlock editor; int renderDelay = 0; Bytes localize, depends, walk; std::vector<ChoreRes> res; std::vector<ChoreAgent> agents; Bytes rest; u32 nRes = 0, nAgents = 0; // rest: undecoded remainder
    bool partial() const { return !rest.empty(); }
    void read(const Bytes& f); Bytes write() const; private: void body(Reader& r);
};
AnimValue* choreCurve(ChoreRes& r, const char* which); // "time", "contribution", "Additive"
void setCurve(AnimValue& v, const std::vector<std::pair<float, float>>& k);
int choreAdd(Chore& c, int agent, u64 anm, float length, float start); void choreRemove(Chore& c, int res); // resource edits keep the agents' lists in step

struct Phoneme { u64 key = 0, anm = 0, chore = 0; float contribution = 1, time = 1; };
struct PhonemeTable { MetaHeader hdr; std::string name; float contribution = 1; std::vector<Phoneme> e; Bytes trailing; void read(const Bytes& f); Bytes write() const; };
void learnPhonemeNames(PhonemeTable& t); // the files only hold hashes; this rebuilds the names from the game's naming pattern
