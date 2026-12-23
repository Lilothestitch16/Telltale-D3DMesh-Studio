// Scenes (.scene): a name, linked scenes, and a list of agents with their property sets.
#pragma once
#include "anim.h"
struct SceneAgent { std::string name; PropBlock props; };
struct SceneFile {
    MetaHeader hdr; bool hidden = false; std::string name; std::vector<std::pair<u64, u64>> refs; std::vector<SceneAgent> agents; Bytes trailing;
    void read(const Bytes& f); Bytes write() const; int find(const std::string& agent) const; std::string freeName(const std::string& base) const;
};
// Where an agent starts. Adventure scenes keep it in one "location" value, effect scenes in separate start position and rotation values.
struct Place { std::string agent; u64 node = 0; float q[4] = { 0, 0, 0, 1 }, p[3] = {}; bool any = false; };
Place getPlace(const PropSet& ps); void setPlace(PropSet& ps, const Place& p);
bool propBool(const PropSet& ps, u64 key, bool def); void renameAgent(SceneFile& s, int i, const std::string& to); void learnAgentFiles(const SceneFile& s);
enum AgentKind { AK_SETTINGS, AK_OBJECT, AK_CHARACTER, AK_CAMERA, AK_LIGHT, AK_RIG, AK_GROUP, AK_FX, AK_TRIGGER, AK_COUNT };
AgentKind agentKind(const SceneFile& s, const SceneAgent& a);
static const u64 K_LOCATION = 0xcdab21b527f20135ull;
