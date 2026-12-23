#pragma once
#include "render.h"
#include "model.h"
#include "anim.h"
#include "scenefile.h"
#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "../imgui/imgui.h"
enum class Kind { Mesh, Skel, Prop, Tex, Anim, Chore, Phon, Scene };
struct Doc; struct SceneInst { int agent; u64 mesh; M4 m; };
struct SceneView { bool stale = true; int sel = -1; std::vector<M4> world; std::vector<int> parent; std::vector<char> kind, hide, gone; std::vector<SceneInst> inst; std::vector<std::string> missing; std::set<std::string> off; }; // hide: 1 starts hidden, 2 in a hidden group; off: hidden in the view only
struct DrawItem { Doc* d; M4 m; bool origin; Doc* scene; int agent; };
struct Snap { int geo = 0; std::vector<Resource> res; std::vector<Joint> j; PropSet ps; AnimFile an; Chore ch; PhonemeTable pt; SceneFile sc; };
struct Doc {
    Kind kind; int id; fs::path path; std::string label; Bytes saved; bool visible = true, dirty = false, touched = false; int mat = 0;
    Mesh mesh; Skeleton skel; std::vector<M4> bindInv; PropFile prop; AnimFile an; Chore ch; PhonemeTable pt; SceneFile scn; SceneView sv; GpuTex tex; float ctr[3], rad = -1; fs::path nhPath; u64 nh = 0; u64 nameHash() { if (!nh || nhPath != path) { nhPath = path; nh = crc64(path.filename().u8string()); } return nh; } GpuMesh gm; std::vector<Vertex> posed; std::vector<MatData> md; std::vector<std::string> matName;
    Snap cur; std::vector<Snap> undo, redo; int geo = 0; std::map<int, std::shared_ptr<Mesh>> geos; // geometry versions, for undoing an import
    std::vector<char> hidden; bool open = false; bool shown(int m) const { return m < 0 || m >= (int)hidden.size() || !hidden[m]; } bool timed() const { return kind == Kind::Anim || kind == Kind::Chore || kind == Kind::Phon; } Snap snap() const; void restore(const Snap& s); Bytes write() const; PropSet* material(int i); void refreshMaterials(); ~Doc() { gm.free(); if (tex.id) glDeleteTextures(1, &tex.id); }
};
bool hasViewData(const Doc& d, int view);
struct ShaderSlot { std::string title, stem, vs, fs, savedVs, savedFs; u64 base = 0; Program prog; bool custom = false; fs::file_time_type mtF{}, mtV{}; };
struct Cam { float yaw = .45f, pitch = .12f, dist = 3.2f, tgt[3] = { 0, 1, 0 }; };
struct ImportJob { std::shared_ptr<Model> model; fs::path path; int doc = -1; ImportOptions opt; std::vector<char> matched; std::string error; bool open = false; };
struct App {
    ImportJob imp; bool askExport = false, pmxFx = true, pmxNames = true; float exportScale = 1; void startImport(const fs::path& p); void importDialog(); void exportDialog(); void doExport(const fs::path& p, bool all, bool bones, bool tex, bool colors, bool anim = false); std::vector<std::string> matNames(Doc& d); int addImage(Model& m, u64 h, bool normal, std::map<u64, int>& have);
    HWND hwnd = nullptr; float ui = 1; std::vector<std::unique_ptr<Doc>> docs; int sel = -1, nextId = 1, joint = -1; Cam cam; Target rt; GpuTex white; GpuMesh sphere; size_t sphereIdx = 0;
    std::vector<float> pose; std::map<int, std::vector<float>> poses; int skelId = -1, skelSel = -2; void pickSkeleton(); void frameJoint(int j);                 // euler offsets per joint, preview only
    // playback: one animation, chore or phoneme table at a time drives the skeleton
    int playId = -1, choreRes = -1, choreAgent = 0, phon = 0; float playT = 0, speed = 1, strength = 1; bool playing = false, loop = true, animOn = true, animStale = true; std::vector<JointPose> animLocal; std::map<u64, std::shared_ptr<AnimFile>> animCache;
    Doc* playDoc(); float playLength(Doc& d); const Anim* animFor(u64 h); std::vector<u64> bonesOf(Doc& d); void evalPose(Doc& d, float t, std::vector<JointPose>& out); void updatePlayer(); void seek(float t); void animPanel(); void texturePanel(); void startReplace(const fs::path& image, const fs::path& target); void dropImage(const fs::path& p); void replaceDialog(); void textureMenu(const fs::path& file); void exportFiles(const std::vector<fs::path>& files, int format); void askReplace(const fs::path& target); void textureMenuFile(); void runExports(); struct TexEdit { Bytes b; bool saved = false; }; std::map<fs::path, TexEdit> texEdits; /* replaced textures that are not written yet; saved: a copy was saved under another name */ Bytes texBytes(const fs::path& p) { auto i = texEdits.find(p); return i == texEdits.end() ? readFile(p) : i->second.b; } bool texUnsaved(const fs::path& p) { auto i = texEdits.find(p); return i != texEdits.end() && !i->second.saved; } void refreshTexture(const fs::path& p); bool saveTexture(const fs::path& p, bool as); void revertTexture(const fs::path& p); fs::path viewedTexture(); std::vector<std::pair<fs::path, fs::path>> exportQueue; size_t exportDone = 0, exportBad = 0; int texScope = 0; bool showTextures = false; void findSkeletonFor(Doc& d);
    // assets
    std::mutex mx; std::unordered_map<u64, fs::path> index; std::vector<std::pair<std::string, u64>> files; std::vector<fs::path> folders; std::atomic<int> scanning{ 0 }; std::atomic<bool> indexChanged{ false }, quitting{ false };
    std::unordered_map<u64, GpuTex> texCache; std::unordered_map<u64, fs::path> texOverride; std::map<u64, std::unique_ptr<PropFile>> parents;
    // scenes
    std::map<u64, std::unique_ptr<Doc>> scnMeshes; std::vector<DrawItem> items; bool scnLoaded = false, scnMarkers = true, scnNames = false, scnHidden = false; int scnPending = 0, scnKinds = 0x1bf & ~(1 << AK_LIGHT), scnHot = -1, scnHotDoc = -1, camDoc = -1; std::string camAgent;
    Doc* sceneMesh(u64 h, bool load); void updateScene(Doc& d); bool agentShown(Doc& d, int i, bool mesh); std::vector<DrawItem> drawItems(); Doc* sceneDoc(); bool throughCamera(M4& w, float& fov); void frameAgent(Doc& d, int i); void frameScene(Doc& d); void sceneOverlay(ImVec2 p0, ImVec2 sz, bool hov); void sceneToolbar();
    // view
    bool gb = false, gbShadow = true; float gbThreshold = .22f, gbSoft = .05f, gbAlpha = 1, gbNear = 50, gbFar = 100; void gbDefaults() { gbShadow = true; gbThreshold = .22f; gbSoft = .05f; gbAlpha = 1; gbNear = 50; gbFar = 100; }
    int view = 0, detailUV = 0, lod = 0, bands = 0; bool grid = true, outline = true, wire = false, bones = false, boneNames = false, cull = false, turntable = false; float lineScale = 1, detail = 1, exposure = 1, keyInt = 2.2f, rimInt = .2f, amb = .5f, lightYaw = 35, lightPitch = 40, bg[3] = { .115f, .125f, .14f }, clay[3] = { .21f, .20f, .19f }; double flash = 0;
    std::vector<std::unique_ptr<ShaderSlot>> shaders; Program flat; int shaderSel = 0; fs::path shaderDir, cfgDir;
    std::vector<std::pair<int, std::string>> log; std::string toast; double toastT = 0; bool toastErr = false, wantQuit = false, quit = false, showHelp = false, resetLayout = false; int closeAsk = -1;
    // clipboard for whole materials
    std::shared_ptr<PropSet> clip;
    Doc* active() { return sel >= 0 && sel < (int)docs.size() ? docs[sel].get() : nullptr; }
    Doc* meshDoc(); Doc* skelDoc();
    void say(const std::string& s, bool err = false); void open(const fs::path& p, bool frame = true); void closeDoc(int i); bool save(Doc& d, bool as); void commit(); void doUndo(bool redo);
    void addFolder(const fs::path& p, bool recursive); void indexFile(const fs::path& p); fs::path findAsset(u64 h);
    GpuTex* texture(u64 h); PropSet* parentSet(u64 h); const Entry* lookup(PropSet& ps, u64 key, u64* type, bool* own = nullptr, int depth = 0);
    void initShaders(); void loadShaderFiles(ShaderSlot& s); void saveShader(ShaderSlot& s); void pollShaders(); ShaderSlot* shaderFor(PropSet& ps);
    void bindMaterial(Program& p, PropSet& ps, bool sceneOnly = false); void renderScene(int w, int h); void repose(); void frameAll(); void loadCfg(); void saveCfg();
    void frame(); void viewport(); void scenePanel(); void assetPanel(); void materialPanel(); void propPanel(); void skeletonPanel(); void shaderPanel(); void lightPanel(); void logPanel(); void menu();
    M4 viewM, projM, vp; float eye[3];
};
extern App A;
std::string u8s(const fs::path& p); std::vector<fs::path> dlgOpen(const wchar_t* filter, bool multi); fs::path dlgSave(const wchar_t* filter, const fs::path& suggest); fs::path dlgFolder();
bool symbolInput(const char* id, u64& h); bool editValue(u64 type, u64 key, Value& v); bool editPropSet(PropSet& ps, const char* filter, int depth = 0); std::string keyLabel(u64 k); void help(const char* t);
bool addPropertyPopup(PropSet& ps, const MatData* md); void compiledInfo(Value& v, bool& changed);
void choreInspector(Doc& d); void sceneInspector(Doc& d); M4 inverseAffine(const M4& a);
GLuint thumbnail(GpuTex* t); void viewTexture(u64 h); void viewTextureDoc(int id);
