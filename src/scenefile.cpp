#include "scenefile.h"
#include <algorithm>
#include <cstring>
static size_t openBlock(Reader& r) { size_t s = r.p; u32 n = r.U32(); if (n < 4 || n > r.n - s) throw ParseError("Bad block size at offset " + std::to_string(s)); return s + n; }
static std::string bstr(Reader& r) { size_t e = openBlock(r); u32 n = r.count(1); Bytes b = r.bytes(n); if (r.p != e) throw ParseError("Block size mismatch at offset " + std::to_string(r.p)); return std::string(b.begin(), b.end()); }
static void bstr(Writer& w, const std::string& s) { w.put((u32)s.size() + 8); w.put((u32)s.size()); w.raw((const u8*)s.data(), s.size()); }
void SceneFile::read(const Bytes& f) {
    Reader h(f); hdr.read(h); if (hdr.debugSize || hdr.asyncSize || hdr.defaultSize > f.size() - h.p) throw ParseError("Unexpected section sizes in the file header."); Reader r(f.data(), h.p + hdr.defaultSize, h.p);
    u8 c = r.U8(); if (c != '0' && c != '1') throw ParseError("This scene has an unknown layout."); hidden = c == '1'; name = bstr(r); refs.clear(); agents.clear(); size_t e = openBlock(r); u32 n = r.count(16); for (u32 i = 0; i < n; i++) { u64 a = r.U64(), t = r.U64(); refs.push_back({ a, t }); } if (r.p != e) throw ParseError("Unexpected data in the list of linked scenes.");
    e = openBlock(r); n = r.count(12); agents.reserve(n); for (u32 i = 0; i < n; i++) { SceneAgent a; a.name = bstr(r); a.props.read(r); agents.push_back(std::move(a)); } if (r.p != e) throw ParseError("Unexpected data in the list of agents."); trailing.assign(r.d + r.p, r.d + r.n);
}
Bytes SceneFile::write() const {
    Writer w; w.put((u8)(hidden ? '1' : '0')); bstr(w, name); size_t b = w.beginBlock(); w.put((u32)refs.size()); for (auto& x : refs) { w.put(x.first); w.put(x.second); } w.endBlock(b); b = w.beginBlock(); w.put((u32)agents.size()); for (auto& a : agents) { bstr(w, a.name); a.props.write(w); } w.endBlock(b); w.raw(trailing); MetaHeader h = hdr; h.defaultSize = (u32)w.b.size(); Writer f; h.write(f); f.raw(w.b); return f.b;
}

static const u64 K_POS = crc64("Scene: Start Position"), K_ROT = 0x53f29be330d2d613ull, K_ATT = crc64("Scene: Attached"), K_AAGENT = crc64("Scene: Attach Agent"), K_ANODE = crc64("Scene: Attach Node");
int SceneFile::find(const std::string& n) const { u64 h = crc64(n); for (size_t i = 0; i < agents.size(); i++) if (agents[i].name.size() == n.size() && crc64(agents[i].name) == h) return (int)i; return -1; }
std::string SceneFile::freeName(const std::string& base) const { if (find(base) < 0) return base; std::string b = base; while (b.size() > 1 && isdigit((u8)b.back())) b.pop_back(); for (int k = 2;; k++) { std::string n = b + std::to_string(k); if (find(n) < 0) return n; } }
bool propBool(const PropSet& ps, u64 key, bool def) { u64 t = 0; auto* e = ps.find(key, &t); return e && propType(t) == PT::Bool ? e->v.at<u8>() == '1' || e->v.at<u8>() == 1 : def; }
Place getPlace(const PropSet& ps) {
    Place r; u64 t = 0; if (auto* e = ps.find(K_LOCATION, &t)) if (propType(t) == PT::Location) { Location l; if (l.read(e->v)) { r.agent = l.agent; r.node = l.node; memcpy(r.q, l.q, 16); memcpy(r.p, l.p, 12); r.any = true; return r; } }
    if (auto* e = ps.find(K_POS, &t)) if (propType(t) == PT::Vec3) { for (int k = 0; k < 3; k++) r.p[k] = e->v.at<float>(k * 4); r.any = true; }
    if (auto* e = ps.find(K_ROT, &t)) if (propType(t) == PT::Quat) { for (int k = 0; k < 4; k++) r.q[k] = e->v.at<float>(k * 4); r.any = true; }
    if (propBool(ps, K_ATT, false)) { if (auto* e = ps.find(K_AAGENT, &t)) if (propType(t) == PT::String) r.agent = e->v.str(); if (auto* e = ps.find(K_ANODE, &t)) if (propType(t) == PT::Symbol) r.node = e->v.at<u64>(); }
    return r;
}
void setPlace(PropSet& ps, const Place& p) {
    bool old = !ps.find(K_LOCATION) && (ps.find(K_POS) || ps.find(K_ROT)); auto put = [&](const char* type, u64 key, const Value& v) { u64 t = 0; if (auto* e = ps.find(key, &t)) { if (t == crc64(type)) { e->v = v; return; } ps.remove(key); } ps.add(crc64(type), key, v); };
    if (!old) { Location l; l.agent = p.agent; l.node = p.node; memcpy(l.q, p.q, 16); memcpy(l.p, p.p, 12); Value v; l.write(v); put("LocationInfo", K_LOCATION, v); return; }
    Value v; for (int k = 0; k < 3; k++) v.set(p.p[k], k * 4); put("Vector3", K_POS, v); v = Value(); for (int k = 0; k < 4; k++) v.set(p.q[k], k * 4); put("Quaternion", K_ROT, v);
    if (p.agent.empty() && getPlace(ps).agent.empty()) return; // an unused attachment name is left alone
    v = Value(); v.set((u8)(p.agent.empty() ? '0' : '1')); put("bool", K_ATT, v); u64 t = 0; v = Value(); if (auto* e = ps.find(K_AAGENT, &t)) v = e->v; else v.raw.assign(4, 0); v.setStr(p.agent); put("String", K_AAGENT, v); v = Value(); v.set(p.node); put("Symbol", K_ANODE, v);
}
void renameAgent(SceneFile& s, int i, const std::string& to) { // attachments and light rigs point at agents by name
    std::string from = s.agents[i].name; u64 a = crc64(from), b = crc64(to); addName(to); s.agents[i].name = to; if (a == b) return;
    for (auto& g : s.agents) if (g.props.ok) { Place p = getPlace(g.props.ps); if (!p.agent.empty() && crc64(p.agent) == a) { p.agent = to; if (p.node == a) p.node = b; setPlace(g.props.ps, p); }
        for (auto& t : g.props.ps.groups) { PT k = propType(t.type); if (k == PT::Symbol) { for (auto& e : t.e) if (e.v.at<u64>() == a) e.v.set(b); } else if (k == PT::SymbolArray && nameOf(t.type).find("Symbol") != std::string::npos) for (auto& e : t.e) for (size_t o = 4; o + 8 <= e.v.raw.size(); o += 8) if (e.v.at<u64>(o) == a) e.v.set(b, o); } }
}
// An agent's property file is usually named after the agent, minus a counter: this turns the hashes back into names.
void learnAgentFiles(const SceneFile& s) {
    addName(s.name); for (auto& a : s.agents) { addName(a.name); if (!a.props.ok) continue; std::vector<std::string> c; std::string n = a.name; auto digits = [](std::string x) { while (!x.empty() && isdigit((u8)x.back())) x.pop_back(); return x; };
        c.push_back(n); c.push_back(digits(n)); if (!n.empty() && isupper((u8)n.back())) { c.push_back(n.substr(0, n.size() - 1)); c.push_back(digits(c.back())); } auto u = n.rfind('_'); if (u != std::string::npos) c.push_back(n.substr(0, u)); u = n.find('_'); if (u != std::string::npos) c.push_back(n.substr(u + 1)); for (auto e : { "200", "201", "202", "203", "204", "205" }) c.push_back(n + e); c.push_back("obj_" + n);
        for (u64 p : a.props.ps.parents) if (!findName(p)) for (auto& x : c) if (crc64(x + ".prop") == p) { addName(x + ".prop"); addName(x + ".d3dmesh"); break; } }
}
AgentKind agentKind(const SceneFile& s, const SceneAgent& a) {
    std::string n = lower(a.name); if (n == lower(s.name)) return AK_SETTINGS; auto& ps = a.props.ps; auto par = [&](const char* m) { u64 h = crc64(m); return std::find(ps.parents.begin(), ps.parents.end(), h) != ps.parents.end(); }; auto has = [&](const char* k) { return ps.find(crc64(k)) != nullptr; }; auto pre = [&](const char* p) { return n.compare(0, strlen(p), p) == 0; };
    if (par("module_scene.prop") || par("module_post_effect.prop") || par("module_environment.prop") || par("module_enlightensystem.prop") || par("module_viewport.prop")) return AK_SETTINGS;
    if (pre("trigger_") || par("trigger.prop") || has("Trigger Exited Callback")) return AK_TRIGGER; if (has("CinRig - Light Agent Key") || pre("lightrig_")) return AK_RIG;
    if (par("module_env_light.prop") || par("module_cin_light.prop") || par("light.prop") || par("module_lightprobe.prop") || has("EnvLight - Intensity") || has("CinLight - Intensity") || has("Light Intensity")) return AK_LIGHT; if (par("module_camera.prop") || has("Field of View") || pre("cam_")) return AK_CAMERA;
    if (par("group.prop") || pre("group_") || pre("fxgroup_") || (n.size() > 7 && n.compare(n.size() - 7, 7, "_parent") == 0)) return AK_GROUP; if (pre("fx_")) return AK_FX; if (par("module_walk_animator.prop") || has("Footsteps - Volume Adjust") || has("Walk Animation - Idle") || pre("zombie") || pre("deadbody")) return AK_CHARACTER; return AK_OBJECT;
}
