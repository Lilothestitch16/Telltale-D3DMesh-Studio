// Documents, asset lookup, material resolution and scene drawing.
#include "app.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <thread>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "../stb/stb_image_write.h"
App A;
static const u64 T_PROP = crc64("PropertySet"), T_MAT = crc64("T3MaterialData"), K_MAT = crc64("__T3MaterialData__"), K_DIFF = crc64("Material - Diffuse Texture");
std::string u8s(const fs::path& p) { return p.u8string(); }

Snap Doc::snap() const { Snap s; s.geo = geo; if (kind == Kind::Mesh) s.res = mesh.res; else if (kind == Kind::Skel) s.j = skel.j; else if (kind == Kind::Prop) s.ps = prop.ps; else if (kind == Kind::Anim) s.an = an; else if (kind == Kind::Chore) s.ch = ch; else if (kind == Kind::Phon) s.pt = pt; else if (kind == Kind::Scene) s.sc = scn; return s; }
void Doc::restore(const Snap& s) { if (kind == Kind::Mesh) { if (s.geo != geo && geos.count(s.geo)) { mesh = *geos[s.geo]; geo = s.geo; posed = mesh.verts; gm.upload(posed, mesh.idx); } mesh.res = s.res; } else if (kind == Kind::Skel) skel.j = s.j; else if (kind == Kind::Prop) prop.ps = s.ps; else if (kind == Kind::Anim) an = s.an; else if (kind == Kind::Chore) ch = s.ch; else if (kind == Kind::Phon) pt = s.pt; else if (kind == Kind::Scene) { scn = s.sc; sv.stale = true; } refreshMaterials(); }
Bytes Doc::write() const { return kind == Kind::Mesh ? mesh.write() : kind == Kind::Skel ? skel.write() : kind == Kind::Prop ? prop.write() : kind == Kind::Anim ? an.write() : kind == Kind::Chore ? ch.write() : kind == Kind::Phon ? pt.write() : kind == Kind::Scene ? scn.write() : Bytes(); }
PropSet* Doc::material(int i) {
    if (kind == Kind::Prop) return &prop.ps; if (kind != Kind::Mesh || i < 0 || i >= (int)mesh.matToRes.size()) return nullptr;
    int r = mesh.matToRes[i]; return r >= 0 && mesh.res[r].isProp ? &mesh.res[r].ps : nullptr;
}
void Doc::refreshMaterials() {
    md.clear(); matName.clear(); int n = kind == Kind::Mesh ? (int)mesh.matToRes.size() : kind == Kind::Prop ? 1 : 0;
    for (int i = 0; i < n; i++) { MatData m; std::string nm = "Material " + std::to_string(i + 1); if (auto* ps = material(i)) {
            u64 t; if (auto* e = ps->find(K_MAT, &t)) if (t == T_MAT) try { m = parseMatData(e->v.raw.data(), e->v.raw.size()); } catch (...) {}
            if (auto* e = ps->find(K_DIFF)) { nm = nameOf(e->v.at<u64>()); auto d = nm.rfind(".d3dtx"); if (d != std::string::npos) nm.resize(d); } }
        md.push_back(m); matName.push_back(nm); }
}
void App::say(const std::string& s, bool err) { log.push_back({ err, s }); toast = s; toastErr = err; toastT = ImGui::GetTime(); }
Doc* App::meshDoc() { auto* d = active(); if (d && (d->kind == Kind::Mesh || (d->kind == Kind::Prop && !d->md.empty() && !d->md[0].comp.empty()))) return d; for (auto& x : docs) if (x->kind == Kind::Mesh && x->visible) return x.get(); return nullptr; }
Doc* App::skelDoc() { for (auto& x : docs) if (x->kind == Kind::Skel && x->id == skelId) return x.get(); return nullptr; }
// One skeleton drives the view: the selected .skl, or the one that covers most of the selected mesh's bones.
void App::pickSkeleton() {
    Doc *d = active(), *best = nullptr; int now = (d ? d->id : -1) * 1000 + (int)docs.size(); if (now == skelSel && (skelDoc() || skelId < 0)) return; skelSel = now;
    if (d && d->kind == Kind::Skel) best = d;
    else if (d && d->kind == Kind::Mesh && !d->mesh.bones.empty()) { int top = -1; for (auto& x : docs) if (x->kind == Kind::Skel) { std::set<u64> has; for (auto& j : x->skel.j) has.insert(j.name); int s = 0; for (u64 b : d->mesh.bones) s += has.count(b) * 1000; std::string a = lower(x->label), b = lower(d->label); size_t c = 0; while (c < a.size() && c < b.size() && a[c] == b[c]) c++; s += (int)c * 2 + (x->id == skelId); if (s > top) { top = s; best = x.get(); } } }
    else if (d && d->timed()) { int top = 0; auto b = bonesOf(*d); for (auto& x : docs) if (x->kind == Kind::Skel) { std::set<u64> has; for (auto& j : x->skel.j) has.insert(j.name); int s = 0; for (u64 h : b) s += has.count(h) * 1000; if (s) s += x->id == skelId; if (s > top) { top = s; best = x.get(); } } if (!best) best = skelDoc(); }
    else best = skelDoc();
    if (!best) for (auto& x : docs) if (x->kind == Kind::Skel) { best = x.get(); break; }
    int id = best ? best->id : -1; if (id == skelId) return;
    std::string keep; if (auto* o = skelDoc()) { poses[o->id] = pose; if (joint >= 0 && joint < (int)o->skel.j.size()) keep = nameOf(o->skel.j[joint].name); }
    skelId = id; joint = -1; pose.clear(); if (best) { pose = poses[id]; if (pose.size() != best->skel.j.size() * 3) pose.assign(best->skel.j.size() * 3, 0.f); for (size_t i = 0; i < best->skel.j.size(); i++) if (!keep.empty() && nameOf(best->skel.j[i].name) == keep) joint = (int)i; }
    repose();
}

// ---------------------------------------------------------------- assets
extern const std::vector<M4>& jointGlobals();
static bool isImage(const std::string& e) { return e == ".png" || e == ".dds" || e == ".tga" || e == ".jpg" || e == ".jpeg" || e == ".bmp"; }
void App::indexFile(const fs::path& p) {
    std::string e = lower(p.extension().u8string()), n = p.filename().u8string(); bool img = isImage(e);
    if (!img && e != ".d3dtx" && e != ".d3dmesh" && e != ".prop" && e != ".skl" && e != ".anm" && e != ".chore" && e != ".ptable" && e != ".scene") return;
    u64 h = crc64(img ? p.stem().u8string() + ".d3dtx" : n); std::lock_guard<std::mutex> l(mx);
    if (img) { index.emplace(h, p); return; }
    addName(n); auto it = index.find(h); if (it == index.end()) files.push_back({ n, h }); else if (isImage(lower(it->second.extension().u8string()))) files.push_back({ n, h }); index[h] = p;
}
void App::addFolder(const fs::path& p, bool recursive) {
    if (recursive && std::find(folders.begin(), folders.end(), p) == folders.end()) folders.push_back(p);
    auto job = [this, p, recursive] { scanning++; std::error_code ec; auto take = [&](const fs::directory_entry& d) { std::error_code e2; if (d.is_regular_file(e2)) try { indexFile(d.path()); } catch (...) {} };
        try { if (recursive) { for (fs::recursive_directory_iterator i(p, fs::directory_options::skip_permission_denied, ec), e; !ec && i != e && !quitting; i.increment(ec)) take(*i); }
              else for (fs::directory_iterator i(p, fs::directory_options::skip_permission_denied, ec), e; !ec && i != e; i.increment(ec)) take(*i); } catch (...) {}
        { std::lock_guard<std::mutex> l(mx); std::sort(files.begin(), files.end()); } indexChanged = true; scanning--; };
    if (recursive) std::thread(job).detach(); else job();
}
fs::path App::findAsset(u64 h) { std::lock_guard<std::mutex> l(mx); auto i = index.find(h); return i == index.end() ? fs::path() : i->second; }
GpuTex* App::texture(u64 h) {
    if (!h) return nullptr; auto i = texCache.find(h); if (i != texCache.end()) return &i->second;
    GpuTex g; fs::path p; auto o = texOverride.find(h); p = o != texOverride.end() ? o->second : findAsset(h);
    try {
        if (!p.empty()) { if (lower(p.extension().u8string()) == ".d3dtx") { Texture t; t.read(texBytes(p)); g = uploadTexture(t); } else g = loadImageFile(p); g.path = p; if (!g.error.empty()) say(nameOf(h) + ": " + g.error, true); }
        else { std::string n = nameOf(h); // engine utility textures named after their colour
            if (n.size() == 15 && n.compare(0, 6, "color_") == 0 && n.find_first_not_of("0", 6) == 9) { g = solidTexture(0, 0, 0); g.info = "solid black (built in)"; } else g.missing = true; }
    } catch (const std::exception& e) { g.missing = true; g.error = e.what(); say(nameOf(h) + ": " + e.what(), true); }
    return &(texCache[h] = g);
}
PropSet* App::parentSet(u64 h) {
    for (auto& d : docs) if (d->kind == Kind::Prop && crc64(d->path.filename().u8string()) == h) return &d->prop.ps; // an open .prop is used live
    auto i = parents.find(h); if (i != parents.end()) return i->second ? &i->second->ps : nullptr;
    std::unique_ptr<PropFile> f; fs::path p = findAsset(h); if (!p.empty()) try { f = std::make_unique<PropFile>(); f->read(readFile(p)); } catch (const std::exception& e) { f.reset(); say(u8s(p.filename()) + ": " + e.what(), true); }
    auto& r = parents[h] = std::move(f); return r ? &r->ps : nullptr;
}
const Entry* App::lookup(PropSet& ps, u64 key, u64* type, bool* own, int depth) {
    if (own) *own = depth == 0; if (auto* e = ps.find(key, type)) return e; if (depth > 8) return nullptr;
    if (ps.embedded) if (auto* e = lookup(*ps.embedded, key, type, own, depth + 1)) return e;
    for (u64 p : ps.parents) if (auto* q = parentSet(p)) if (auto* e = lookup(*q, key, type, own, depth + 1)) return e;
    return nullptr;
}

// ---------------------------------------------------------------- documents
void App::open(const fs::path& p0, bool doFrame) {
    std::error_code ec; fs::path p = fs::absolute(p0, ec); if (ec) p = p0; if (fs::is_directory(p, ec)) { addFolder(p, true); say("Indexing " + u8s(p)); return; }
    for (size_t i = 0; i < docs.size(); i++) if (docs[i]->path == p) { sel = (int)i; docs[i]->visible = true; return; }
    std::string e = lower(p.extension().u8string()); if (e == ".fbx" || e == ".dae" || e == ".gltf" || e == ".glb") { startImport(p); return; } if (isImage(e)) { dropImage(p); return; } if (e == ".hashdb") { int n = loadNamesFile(p); for (auto& d : docs) d->refreshMaterials(); say(n ? "Added " + std::to_string(n) + " names from " + u8s(p.filename()) : u8s(p.filename()) + " has no names that are not already known."); return; } auto d = std::make_unique<Doc>(); d->id = nextId++; d->path = p; d->label = u8s(p.filename());
    try {
        Bytes f = readFile(p);
        if (e == ".d3dmesh") {
            d->kind = Kind::Mesh; d->mesh.read(f); d->posed = d->mesh.verts; if (d->mesh.idx.empty()) say(d->label + " contains no triangles; its materials can still be edited."); d->gm.upload(d->posed, d->mesh.idx);
            // alternative heads of one character would overlap, so opening one hides the others
            auto part = [](const std::string& n) { auto k = lower(n).rfind("_head"); return k == std::string::npos ? std::string() : lower(n).substr(0, k); }; std::string me = part(d->mesh.name);
            if (!me.empty()) for (auto& x : docs) if (x->kind == Kind::Mesh && part(x->mesh.name) == me) x->visible = false;
        } else if (e == ".skl") { d->kind = Kind::Skel; d->skel.read(f); }
        else if (e == ".prop") { d->kind = Kind::Prop; d->prop.read(f); }
        else if (e == ".d3dtx") { d->kind = Kind::Tex; Texture t; t.read(texBytes(p)); d->dirty = texUnsaved(p); d->tex = uploadTexture(t); d->tex.path = p; if (d->tex.missing) throw ParseError(d->tex.error); }
        else if (e == ".anm") { d->kind = Kind::Anim; d->an.read(f); if (d->an.a.partial()) say(d->label + " uses value types that cannot be decoded. What is known is shown, and the rest is kept as it is.", true); }
        else if (e == ".chore") { d->kind = Kind::Chore; d->ch.read(f); for (auto& a : d->ch.agents) addName(a.name); if (d->ch.partial()) say(d->label + " is only partly understood. The parts shown can be edited, and the rest is kept as it is.", true); }
        else if (e == ".ptable") { d->kind = Kind::Phon; d->pt.read(f); learnPhonemeNames(d->pt); }
        else if (e == ".scene") { d->kind = Kind::Scene; d->scn.read(f); learnAgentFiles(d->scn); for (auto& x : docs) if (x->kind == Kind::Scene) x->visible = false; }
        else throw ParseError("Unsupported file type. Open .d3dmesh, .skl, .prop, .d3dtx, .anm, .chore, .ptable or .scene files.");
        d->saved = d->kind == Kind::Tex ? Bytes() : d->write(); d->cur = d->snap(); d->refreshMaterials();
    } catch (const std::exception& x) { say(d->label + ": " + x.what(), true); return; }
    addFolder(p.parent_path(), false); // textures and parent .prop files are usually alongside
    Doc* q = d.get(); docs.push_back(std::move(d)); sel = (int)docs.size() - 1; say("Opened " + q->label);
    if (q->kind == Kind::Skel) { std::vector<M4> g; for (size_t i = 0; i < q->skel.j.size(); i++) { M4 m = trs(q->skel.j[i].pos, q->skel.j[i].rot); int c = q->skel.j[i].parent; for (int k = 0; c >= 0 && k < 512; k++, c = q->skel.j[c].parent) m = trs(q->skel.j[c].pos, q->skel.j[c].rot) * m; g.push_back(m); q->bindInv.push_back(inverseRigid(m)); } }
    if (q->kind == Kind::Mesh) { // bring in the matching skeleton if it sits next to the mesh
        { fs::path best; size_t bl = 5; std::string mn = lower(q->label); for (fs::directory_iterator i(p.parent_path(), ec), en; !ec && i != en; i.increment(ec)) if (lower(i->path().extension().u8string()) == ".skl") { std::string s = lower(i->path().stem().u8string()); if (s.size() > bl && mn.compare(0, s.size(), s) == 0) { best = i->path(); bl = s.size(); } } if (!best.empty()) { Doc* me = q; bool known = false; for (auto& x : docs) known |= x->path == best; if (!known) { open(best, false); for (size_t i = 0; i < docs.size(); i++) if (docs[i].get() == me) sel = (int)i; } } }
        flash = ImGui::GetTime(); ImGui::SetWindowFocus("Material"); }
    if (q->kind == Kind::Scene) { camDoc = -1; ImGui::SetWindowFocus("Properties"); if (doFrame) frameScene(*q); return; } for (auto& x : docs) x->sv.stale = true;
    if (q->kind == Kind::Prop) ImGui::SetWindowFocus("Properties");
    if (q->timed()) { findSkeletonFor(*q); for (size_t i = 0; i < docs.size(); i++) if (docs[i].get() == q) sel = (int)i; playId = q->id; playT = 0; phon = 0; choreRes = -1; choreAgent = 0; animOn = animStale = true; playing = playLength(*q) > 0 && (q->kind == Kind::Chore || (q->kind == Kind::Anim && animTimes(q->an.a).size() > 1)); ImGui::SetWindowFocus("Animation"); pickSkeleton(); return; }
    pickSkeleton(); repose(); if (doFrame && q->kind == Kind::Skel) { bones = true; ImGui::SetWindowFocus("Skeleton"); } if (doFrame && q->kind != Kind::Tex) { bool m = false; for (auto& x : docs) m |= x->kind == Kind::Mesh && x->visible; if (q->kind != Kind::Skel || !m) frameAll(); }
}
void App::closeDoc(int i) { poses.erase(docs[i]->id); if (docs[i]->id == skelId) { skelId = -1; pose.clear(); joint = -1; } docs.erase(docs.begin() + i); if (sel >= i) sel--; if (sel < 0 && !docs.empty()) sel = 0; skelSel = -2; parents.clear(); for (auto& x : docs) x->sv.stale = true; animStale = true; pickSkeleton(); repose(); }
bool App::save(Doc& d, bool as) {
    if (d.kind == Kind::Tex) return !as && !texUnsaved(d.path) ? true : saveTexture(d.path, as); commit(); fs::path p = d.path; if (as) { p = dlgSave(d.kind == Kind::Mesh ? L"D3DMesh\0*.d3dmesh\0" : d.kind == Kind::Skel ? L"Skeleton\0*.skl\0" : d.kind == Kind::Anim ? L"Animation\0*.anm\0" : d.kind == Kind::Chore ? L"Chore\0*.chore\0" : d.kind == Kind::Phon ? L"Phoneme table\0*.ptable\0" : d.kind == Kind::Scene ? L"Scene\0*.scene\0" : L"Property set\0*.prop\0", d.path); if (p.empty()) return false; }
    try { Bytes b = d.write(); // verify before touching the disk: the output must parse and re-serialise identically
        bool ok = false; if (d.kind == Kind::Mesh) { Mesh m; m.read(b); ok = m.write() == b && m.idx == d.mesh.idx && m.verts.size() == d.mesh.verts.size(); } else if (d.kind == Kind::Skel) { Skeleton s; s.read(b); ok = s.write() == b; } else if (d.kind == Kind::Anim) { AnimFile a; a.read(b); ok = a.write() == b; } else if (d.kind == Kind::Chore) { Chore c; c.read(b); ok = c.write() == b; } else if (d.kind == Kind::Phon) { PhonemeTable t; t.read(b); ok = t.write() == b; } else if (d.kind == Kind::Scene) { SceneFile s; s.read(b); ok = s.write() == b && s.agents.size() == d.scn.agents.size(); } else { PropFile f; f.read(b); ok = f.write() == b; }
        if (!ok) throw ParseError("The result failed its self-check, so nothing was written.");
        std::error_code ec; fs::path bak = p; bak += ".bak"; if (fs::exists(p, ec) && !fs::exists(bak, ec)) { fs::copy_file(p, bak, ec); if (ec) throw ParseError("Could not create the backup copy, so nothing was written."); }
        writeFile(p, b); d.saved = b; d.dirty = false; d.path = p; d.label = u8s(p.filename()); parents.clear(); scnMeshes.clear(); for (auto& x : docs) x->sv.stale = true; animCache.clear(); say("Saved " + d.label); return true;
    } catch (const std::exception& e) { say("Could not save " + d.label + ": " + e.what(), true); return false; }
}
void App::commit() { for (auto& d : docs) if (d->touched) { d->touched = false; d->undo.push_back(std::move(d->cur)); if (d->undo.size() > 100) d->undo.erase(d->undo.begin()); d->redo.clear(); d->cur = d->snap(); d->refreshMaterials(); d->dirty = d->write() != d->saved; animStale = true; if (d->kind == Kind::Skel) repose(); if (d->kind == Kind::Scene || d->kind == Kind::Prop) for (auto& x : docs) x->sv.stale = true; } }
void App::doUndo(bool re) {
    commit(); auto* d = active(); if (!d) return; auto &a = re ? d->redo : d->undo, &b = re ? d->undo : d->redo; if (a.empty()) return;
    b.push_back(std::move(d->cur)); d->cur = std::move(a.back()); a.pop_back(); d->restore(d->cur); d->dirty = d->write() != d->saved; animStale = true; for (auto& x : docs) x->sv.stale = true; repose();
}

// ---------------------------------------------------------------- interchange
std::vector<std::string> App::matNames(Doc& d) { std::vector<std::string> r; for (auto& n : d.matName) { std::string s = n; int k = 2; while (std::find(r.begin(), r.end(), s) != r.end()) s = n + "_" + std::to_string(k++); r.push_back(s); } return r; }
static void pngOut(void* c, void* d, int n) { auto& b = *(Bytes*)c; b.insert(b.end(), (u8*)d, (u8*)d + n); }
int App::addImage(Model& m, u64 h, bool normal, std::map<u64, int>& have) {
    if (!h) return -1; auto it = have.find(h); if (it != have.end()) return it->second; GpuTex* t = texture(h); if (!t || !t->id || t->w < 1 || t->h < 1) return have[h] = -1;
    Bytes px((size_t)t->w * t->h * 4); GLint sw[4]; glBindTexture(GL_TEXTURE_2D, t->id); glPixelStorei(GL_PACK_ALIGNMENT, 1); glGetError(); glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); if (glGetError()) return have[h] = -1; glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, sw);
    for (size_t i = 0; i < px.size(); i += 4) { u8 a[4]; memcpy(a, &px[i], 4); for (int k = 0; k < 4; k++) px[i + k] = sw[k] == GL_ZERO ? 0 : sw[k] == GL_ONE ? 255 : a[sw[k] - GL_RED]; if (normal) { if (t->normalAG) px[i] = px[i + 3]; float x = px[i] / 127.5f - 1, y = px[i + 1] / 127.5f - 1; px[i + 2] = (u8)lrintf((sqrtf(std::max(0.f, 1 - x * x - y * y)) * .5f + .5f) * 255); px[i + 3] = 255; } }
    ModelImage im; std::string n = nameOf(h); auto d = n.rfind('.'); if (d != std::string::npos) n.resize(d); for (char& c : n) if (strchr("<>:\"/\\|?*", c)) c = '_'; im.name = n; stbi_write_png_compression_level = 6; stbi_write_png_to_func(pngOut, &im.png, t->w, t->h, 4, px.data(), t->w * 4); m.images.push_back(std::move(im)); return have[h] = (int)m.images.size() - 1;
}
void App::doExport(const fs::path& p, bool all, bool wantBones, bool tex, bool colors, bool anim) {
    try { bool pmx = lower(p.extension().u8string()) == ".pmx"; Model m; if (pmx) { anim = false; m.pmxNames = pmxNames; auto& x = m.fx; x.on = pmxFx; x.gb = gb; x.gbThreshold = gbThreshold; x.gbSoft = gbSoft; x.gbAlpha = gbAlpha; x.gbNear = gbNear; x.gbFar = gbFar; x.detail = detail; x.exposure = exposure; float k[4][3] = { { keyInt, keyInt * .96f, keyInt * .9f }, { rimInt * .8f, rimInt * .9f, rimInt }, { amb * .9f, amb, amb * 1.1f }, { amb * .4f, amb * .36f, amb * .32f } }; memcpy(x.key, k[0], 12); memcpy(x.rim, k[1], 12); memcpy(x.sky, k[2], 12); memcpy(x.ground, k[3], 12); }
        auto value = [&](PropSet& ps, const char* n, float* v, int c) { for (auto& u : shaders[0]->prog.u) if (u.name == n && u.key) { u64 ty = 0; memcpy(v, u.def, c * 4); if (auto* e = lookup(ps, u.key, &ty)) { if (propType(ty) == PT::Bool) v[0] = e->v.at<u8>() == '1' || e->v.at<u8>() == 1; else memcpy(v, e->v.raw.data(), std::min<size_t>(c * 4, e->v.raw.size())); } } };
        std::map<u64, int> have; std::map<std::string, int> mat; Doc* s = wantBones ? skelDoc() : nullptr; Skeleton orig; if (s) { orig = s->skel; Skeleton f; f.read(orig.file); orig.j = f.j; } // the bind pose, not unsaved edits or the preview pose
        std::vector<DrawItem> out; Doc* one = meshDoc(); if (all) out = items; else for (auto& x : docs) if (x.get() == one) out.push_back({ one, ident(), true, nullptr, -1 });
        for (auto& it : out) { Doc& d = *it.d; if (d.kind != Kind::Mesh) continue; auto nm = matNames(d); std::vector<int> ids; for (size_t i = 0; i < nm.size(); i++) { auto it = mat.find(nm[i]); if (it != mat.end()) { ids.push_back(it->second); continue; } ModelMat t; t.name = nm[i]; if (auto* ps = d.material((int)i)) { auto hv = [&](const char* k) { auto* e = lookup(*ps, crc64(k), nullptr); return e ? e->v.at<u64>() : (u64)0; }; u64 dh = hv("Material - Diffuse Texture"); GpuTex* g = texture(dh); t.alpha = (g && g->id && g->alpha) || (dh && lower(nameOf(dh)).find("alpha") != std::string::npos) || (i < d.md.size() && !d.md[i].comp.empty() && !d.md[i].comp[0].passes.empty() && d.md[i].comp[0].passes[0].blend >= 2); t.hidden = t.alpha && !(g && g->id); if (tex) { t.color = addImage(m, dh, false, have); if (t.hidden) { auto it = have.find(1); if (it == have.end()) { ModelImage im; im.name = "transparent"; u8 px[64] = {}; stbi_write_png_to_func(pngOut, &im.png, 4, 4, 4, px, 16); m.images.push_back(std::move(im)); it = have.emplace(1, (int)m.images.size() - 1).first; } t.color = it->second; } t.normal = addImage(m, hv("Material - Normal Map Texture"), true, have);
                        if (pmx && pmxFx) { float nm = 1, um = 1, gm = 1, hs = 0, ss = 0, ts = 0; value(*ps, "m_enable_normal_maps", &nm, 1); if (!nm) t.normal = -1; value(*ps, "m_use_specular_map", &um, 1); value(*ps, "m_use_gloss_map", &gm, 1); t.glossMap = gm != 0; u64 sh = hv("Material - Specular Map Texture"), eh = hv("Material - Detail Texture"); if (um) { t.spec = addImage(m, sh, false, have); if (t.spec >= 0) t.specSrgb = texture(sh)->info.find("sRGB") != std::string::npos; } t.detail = addImage(m, eh, false, have); if (t.detail >= 0) { t.detailSdf = texture(eh)->sdf; t.detailUV = detailUV; } value(*ps, "m_diffuse_color", t.diffuseColor, 3); value(*ps, "m_detail_color", t.detailColor, 3); value(*ps, "m_specular_color", t.specColor, 3); value(*ps, "m_gloss_intensity", &t.glossScale, 1);
                            value(*ps, "m_hue_shift_enable", &hs, 1); value(*ps, "m_saturation_shift_enable", &ss, 1); value(*ps, "m_tone_shift_enable", &ts, 1); if (hs) value(*ps, "m_hue_shift", &t.hue, 1); if (ss) value(*ps, "m_saturation_shift", &t.sat, 1); if (ts) { value(*ps, "m_tone_shift", &t.tone, 1); value(*ps, "m_tone_shift_tint_color", t.toneColor, 3); } } } } ids.push_back(mat[nm[i]] = (int)m.mats.size()); m.mats.push_back(t); }
            if (it.origin) { addMesh(m, d.mesh, d.path.stem().u8string(), ids, s ? &orig : nullptr, colors); continue; } Mesh c = d.mesh; for (auto& q : c.verts) { xform(it.m, q.p, q.p); for (float* n : { q.n, q.t }) { float r[3], l = 0; for (int k = 0; k < 3; k++) { r[k] = it.m.m[k] * n[0] + it.m.m[4 + k] * n[1] + it.m.m[8 + k] * n[2]; l += r[k] * r[k]; } l = sqrtf(l); for (int k = 0; k < 3; k++) n[k] = l > 1e-12f ? r[k] / l : r[k]; } } addMesh(m, c, it.scene->scn.agents[it.agent].name + "_" + d.path.stem().u8string(), ids, nullptr, colors); }
        if (m.meshes.empty()) throw ParseError("There is nothing visible to export."); if (Doc* pd = anim && s && !m.bones.empty() ? playDoc() : nullptr) { // baked at the game's 30 frames a second, without the preview pose
            ModelAnim an; an.name = pd->path.stem().u8string(); float len = playLength(*pd); int n = std::min(20000, std::max(1, (int)ceilf(len * 30 - .001f))); std::unordered_map<std::string, int> by; for (size_t i = 0; i < orig.j.size(); i++) by.emplace(nameOf(orig.j[i].name), (int)i); std::vector<JointPose> lp; for (int f = 0; f <= n; f++) { float t = std::min(len, f / 30.f); if (f == n) t = len; if (f && t <= an.time.back()) break; an.time.push_back(t); evalPose(*pd, t, lp); for (auto& b : m.bones) { ModelBone k = b; auto it = by.find(b.name); if (it != by.end() && it->second < (int)lp.size()) { auto& q = lp[it->second]; if (q.hasPos) memcpy(k.pos, q.pos, 12); if (q.hasRot) memcpy(k.rot, q.rot, 16); } k.name.clear(); an.pose.push_back(k); } } m.anims.push_back(std::move(an)); } scaleModel(m, exportScale); exportModel(m, p); for (auto& n : m.notes) log.push_back({ 1, n }); size_t t = 0; for (auto& q : m.meshes) t += q.triMat.size(); say("Exported " + u8s(p.filename()) + ": " + std::to_string(m.meshes.size()) + (m.meshes.size() == 1 ? " mesh, " : " meshes, ") + std::to_string(t) + " triangles" + (m.bones.empty() ? "" : ", " + std::to_string(m.bones.size()) + " bones") + (m.images.empty() ? "" : ", " + std::to_string(m.images.size()) + " textures") + (m.anims.empty() ? "" : ", animation " + m.anims[0].name) + (pmx && pmxFx ? ", with shader" : ""));
    } catch (const std::exception& e) { say(std::string("Export failed: ") + e.what(), true); }
}
void App::startImport(const fs::path& p) {
    Doc* d = meshDoc(); if (!d || d->kind != Kind::Mesh) { say("Open the .d3dmesh you want to change first, then import the model into it. The game mesh supplies the materials and vertex layout.", true); return; }
    try { ImportJob j; j.model = std::make_shared<Model>(importModel(p)); j.path = p; j.doc = d->id; auto& M = *j.model; std::string stem = lower(d->path.stem().u8string()); bool named = false; for (auto& q : M.meshes) named |= lower(importName(q.name)) == stem; for (auto& q : M.meshes) j.opt.use.push_back(!named || lower(importName(q.name)) == stem);
        auto nm = matNames(*d); std::vector<u32> cnt(nm.size(), 0); if (!d->mesh.lods.empty()) for (auto& b : d->mesh.lods[0].batches) if (b.material >= 0 && b.material < (int)cnt.size()) cnt[b.material] += b.prims; int big = cnt.empty() ? -1 : (int)(std::max_element(cnt.begin(), cnt.end()) - cnt.begin());
        for (auto& t : M.mats) { std::string a = lower(importName(t.name)); int k = -1; for (size_t i = 0; i < nm.size(); i++) if (lower(nm[i]) == a) k = (int)i; j.matched.push_back(k >= 0); j.opt.matMap.push_back(k >= 0 ? k : big); }
        j.opt.scale = suggestScale(M, d->mesh, j.opt.use); j.open = true; imp = std::move(j);
    } catch (const std::exception& e) { say(u8s(p.filename()) + ": " + e.what(), true); }
}
// ---------------------------------------------------------------- skeleton
static void globals(Doc* s, const std::vector<float>& pose, const std::vector<JointPose>& an, std::vector<M4>& g) {
    size_t n = s->skel.j.size(); g.assign(n, ident()); std::vector<char> st(n, 0);
    std::function<void(int, int)> go = [&](int i, int depth) { if (st[i]) return; st[i] = 1; auto& j = s->skel.j[i]; float q[4], ps[3]; memcpy(q, j.rot, 16); memcpy(ps, j.pos, 12); if (an.size() == n) { if (an[i].hasRot) memcpy(q, an[i].rot, 16); if (an[i].hasPos) memcpy(ps, an[i].pos, 12); } if (pose.size() == n * 3) { float e[4]; quatFromEuler(&pose[i * 3], e); quatMul(q, e, q); }
        M4 l = trs(ps, q); if (j.parent >= 0 && depth < 512) { go(j.parent, depth + 1); g[i] = g[j.parent] * l; } else g[i] = l; };
    for (size_t i = 0; i < n; i++) go((int)i, 0);
}
static std::vector<M4> gGlobals;
void App::repose() {
    Doc* s = skelDoc(); gGlobals.clear(); if (s) globals(s, pose, animLocal, gGlobals);
    for (auto& d : docs) if (d->kind == Kind::Mesh) {
        d->posed = d->mesh.verts; if (s && d->mesh.skinned) {
            std::unordered_map<u64, int> by; for (size_t i = 0; i < s->skel.j.size(); i++) by[s->skel.j[i].name] = (int)i;
            std::vector<M4> m; for (u64 b : d->mesh.bones) { auto i = by.find(b); m.push_back(i == by.end() ? ident() : gGlobals[i->second] * s->bindInv[i->second]); }
            for (auto& v : d->posed) { float p[3] = {}, n[3] = {}, t[3] = {}; for (int k = 0; k < 4; k++) { float w = v.bw[k]; if (w <= 0 || v.bi[k] >= m.size()) continue; const float* M = m[v.bi[k]].m; for (int i = 0; i < 3; i++) { p[i] += w * (M[i] * v.p[0] + M[4 + i] * v.p[1] + M[8 + i] * v.p[2] + M[12 + i]); n[i] += w * (M[i] * v.n[0] + M[4 + i] * v.n[1] + M[8 + i] * v.n[2]); t[i] += w * (M[i] * v.t[0] + M[4 + i] * v.t[1] + M[8 + i] * v.t[2]); } } memcpy(v.p, p, 12); memcpy(v.n, n, 12); memcpy(v.t, t, 12); } }
        d->gm.update(d->posed); }
}
const std::vector<M4>& jointGlobals() { return gGlobals; }
void App::frameAll() {
    float a[3] = { 9e9f, 9e9f, 9e9f }, b[3] = { -9e9f, -9e9f, -9e9f }; bool any = false; Doc* act = active();
    if (act && act->kind == Kind::Prop && meshDoc() == act) { cam.tgt[0] = cam.tgt[2] = 0; cam.tgt[1] = 1; cam.dist = 3.4f; return; }
    camDoc = -1; if (act && act->kind == Kind::Scene && act->visible) { if (act->sv.sel >= 0) frameAgent(*act, act->sv.sel); else frameScene(*act); return; } bool scene = false; for (auto& d : docs) scene |= d->kind == Kind::Scene && d->visible; if (scene) { if (!(act && act->kind == Kind::Mesh && act->visible)) { frameScene(*sceneDoc()); return; } for (auto& i : items) if (i.d == act && i.scene) { frameAgent(*i.scene, i.agent); return; } }
    for (auto& d : docs) if (d->kind == Kind::Mesh && d->visible) for (auto& v : d->posed) { any = true; for (int k = 0; k < 3; k++) { a[k] = std::min(a[k], v.p[k]); b[k] = std::max(b[k], v.p[k]); } }
    if (!any) for (auto& g : jointGlobals()) { any = true; for (int k = 0; k < 3; k++) { a[k] = std::min(a[k], g.m[12 + k]); b[k] = std::max(b[k], g.m[12 + k]); } }
    if (!any) return; float r = 0; for (int k = 0; k < 3; k++) { cam.tgt[k] = (a[k] + b[k]) / 2; r += (b[k] - a[k]) * (b[k] - a[k]); } cam.dist = std::max(sqrtf(r) * 1.55f, .05f);
}

void App::frameJoint(int j) { // zoom to a joint and whatever hangs off it
    auto* s = skelDoc(); auto& g = gGlobals; if (!s || j < 0 || j >= (int)g.size()) return; float r = .02f; const float* c = g[j].m + 12;
    for (size_t i = 0; i < g.size(); i++) { int p = s->skel.j[i].parent; if ((int)i != s->skel.j[j].parent && p != j) continue; float d = 0; for (int k = 0; k < 3; k++) d += (g[i].m[12 + k] - c[k]) * (g[i].m[12 + k] - c[k]); r = std::max(r, sqrtf(d)); }
    memcpy(cam.tgt, c, 12); cam.dist = std::min(std::max(r * 5.f, .3f), 4.f); bones = true;
}
// ---------------------------------------------------------------- shaders
void App::initShaders() {
    auto add = [&](const char* t, const char* stem, const char* v, const char* f) { auto s = std::make_unique<ShaderSlot>(); s->title = t; s->stem = stem; s->vs = v; s->fs = f; shaders.push_back(std::move(s)); };
    add("Surface (all materials)", "surface", SRC_VERT, SRC_FRAG); add("Ink outline", "outline", SRC_LINE_VERT, SRC_LINE_FRAG);
    for (auto& s : shaders) { if (!s->prog.build(s->vs, s->fs)) say("Built-in shader failed to compile on this graphics driver: " + s->prog.error, true); s->savedVs = s->vs; s->savedFs = s->fs; }
    flat.build(SRC_VERT, SRC_FLAT_FRAG); std::error_code ec;
    for (fs::directory_iterator i(shaderDir, ec), e; !ec && i != e; i.increment(ec)) { std::string n = u8s(i->path().filename()); if (n.size() == 26 && n.compare(0, 5, "base_") == 0 && n.substr(21) == ".frag") { u64 h = strtoull(n.substr(5, 16).c_str(), nullptr, 16); if (!h) continue; auto s = std::make_unique<ShaderSlot>(); s->base = h; s->stem = n.substr(0, 21); s->title = "Only: " + nameOf(h); s->vs = SRC_VERT; s->fs = SRC_FRAG; shaders.push_back(std::move(s)); } }
    for (auto& s : shaders) loadShaderFiles(*s);
}
void App::loadShaderFiles(ShaderSlot& s) {
    std::error_code ec; bool any = false; for (int i = 0; i < 2; i++) { fs::path p = shaderDir / (s.stem + (i ? ".frag" : ".vert")); auto t = fs::last_write_time(p, ec); if (ec) continue; auto& mt = i ? s.mtF : s.mtV; if (t == mt) continue; mt = t; try { Bytes b = readFile(p); std::string x(b.begin(), b.end()); x.erase(std::remove(x.begin(), x.end(), '\r'), x.end()); (i ? s.fs : s.vs) = x; (i ? s.savedFs : s.savedVs) = x; any = s.custom = true; } catch (...) {} }
    if (any) { if (s.prog.build(s.vs, s.fs)) say("Loaded shader " + s.title); else say("Shader \"" + s.title + "\" has errors. The last working version is still in use.", true); }
}
void App::saveShader(ShaderSlot& s) {
    std::error_code ec; fs::create_directories(shaderDir, ec); try { for (int i = 0; i < 2; i++) { fs::path p = shaderDir / (s.stem + (i ? ".frag" : ".vert")); auto& x = i ? s.fs : s.vs; writeFile(p, Bytes(x.begin(), x.end())); (i ? s.mtF : s.mtV) = fs::last_write_time(p, ec); } s.savedVs = s.vs; s.savedFs = s.fs; s.custom = true; say("Saved shader to " + u8s(shaderDir)); } catch (const std::exception& e) { say(std::string("Could not save the shader: ") + e.what(), true); }
}
void App::pollShaders() { static double t = 0; double n = ImGui::GetTime(); if (n - t < 1) return; t = n; for (auto& s : shaders) if (s->vs == s->savedVs && s->fs == s->savedFs) loadShaderFiles(*s); }
ShaderSlot* App::shaderFor(PropSet& ps) { if (!view) for (auto& s : shaders) if (s->base && s->prog.id) for (u64 p : ps.parents) if (p == s->base) return s.get(); return shaders[0].get(); }

// ---------------------------------------------------------------- drawing
void App::bindMaterial(Program& p, PropSet& ps, bool) {
    int unit = 0; bool ag = false, sdf = false;
    for (auto& u : p.u) { if (!u.key) continue; u64 ty = 0;
        if (u.name[0] == 'm') { float v[4]; memcpy(v, u.def, 16); bool set = false; if (u.type == GL_BOOL || u.type == GL_INT) { GLint x = 0; memcpy(&x, u.def, 0); x = (int)u.def[0];
                if (auto* e = lookup(ps, u.key, &ty)) { PT t = propType(ty); x = t == PT::Bool ? e->v.at<u8>() == '1' || e->v.at<u8>() == 1 : t == PT::Float ? (int)e->v.at<float>() : e->v.at<int>(); } glUniform1i(u.loc, x); continue; }
            if (auto* e = lookup(ps, u.key, &ty)) { size_t n = std::min<size_t>(e->v.raw.size() / 4, 4); PT t = propType(ty); if (t == PT::Float || t == PT::Vec2 || t == PT::Vec3 || t == PT::Vec4 || t == PT::Color) { memcpy(v, e->v.raw.data(), n * 4); set = true; } } (void)set;
            if (u.type == GL_FLOAT) glUniform1f(u.loc, v[0]); else if (u.type == GL_FLOAT_VEC2) glUniform2fv(u.loc, 1, v); else if (u.type == GL_FLOAT_VEC3) glUniform3fv(u.loc, 1, v); else if (u.type == GL_FLOAT_VEC4) glUniform4fv(u.loc, 1, v); }
        else { GpuTex* t = nullptr; if (auto* e = lookup(ps, u.key, &ty)) if (e->v.raw.size() == 8) t = texture(e->v.at<u64>()); bool ok = t && t->id;
            if (u.name[0] == 'h') glUniform1i(u.loc, ok); else if (unit < 15) { glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(GL_TEXTURE_2D, ok ? t->id : white.id); glUniform1i(u.loc, unit++); if (ok && u.name == "t_normal_map_texture") ag = t->normalAG; if (ok && u.name == "t_detail_texture") sdf = t->sdf; } } }
    glActiveTexture(GL_TEXTURE0); glUniform1i(p.at("u_normal_ag"), ag); glUniform1i(p.at("u_detail_sdf"), sdf);
}
static M4 perspective(float fov, float asp, float n, float f) { M4 r{}; float t = 1 / tanf(fov / 2); r.m[0] = t / asp; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f); return r; }
bool hasViewData(const Doc& d, int v) { auto& m = d.mesh; int uv = v == 5 ? 1 : v == 6 ? 2 : v == 13 ? 3 : v == 14 ? 4 : 0; if (uv) return m.uvLayers >= uv; if (v == 15 || v == 17) return m.colorLayer[0]; if (v == 16 || v == 7) return m.colorLayer[1]; return true; }
// Transparency comes from the texture's own alpha mode; the name is the only hint while the file is missing.
static bool seeThrough(Doc& d, int mi, bool* found = nullptr) {
    PropSet* ps = d.material(mi); auto* e = ps ? A.lookup(*ps, K_DIFF, nullptr) : nullptr; u64 h = e ? e->v.at<u64>() : 0; GpuTex* t = A.texture(h); bool have = t && t->id; if (found) *found = have;
    bool b = (have && t->alpha) || (h && (!have || lower(t->path.extension().u8string()) != ".d3dtx") && lower(nameOf(h)).find("alpha") != std::string::npos);
    return b || (mi >= 0 && mi < (int)d.md.size() && !d.md[mi].comp.empty() && !d.md[mi].comp[0].passes.empty() && d.md[mi].comp[0].passes[0].blend >= 2);
}
// The floor grid is part of the scene, so the model covers the lines behind it.
template<class F> static void drawGrid(F setup) {
    static GpuMesh g; if (!g.vao) { std::vector<Vertex> v; std::vector<u32> x; for (int centre = 0; centre < 2; centre++) for (int i = -5; i <= 5; i++) if ((i == 0) == (centre == 1)) for (int a = 0; a < 2; a++) for (int e = -1; e <= 1; e += 2) { Vertex q{}; q.p[a ? 0 : 2] = i * .5f; q.p[a ? 2 : 0] = e * 2.5f; q.n[1] = 1; q.t[0] = q.t[3] = 1; x.push_back((u32)v.size()); v.push_back(q); } g.upload(v, x); }
    glEnable(GL_BLEND); glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(0); glBindVertexArray(g.vao); const float dim[4] = { .59f, .63f, .69f, .13f }, mid[4] = { .78f, .82f, .88f, .28f }; setup(dim); glDrawElements(GL_LINES, 40, GL_UNSIGNED_INT, nullptr); setup(mid); glDrawElements(GL_LINES, 4, GL_UNSIGNED_INT, (void*)(size_t)160); glDepthMask(1); glDisable(GL_BLEND);
}
static float reach(const M4& m) { float r = 0; for (int c = 0; c < 3; c++) r = std::max(r, sqrtf(m.m[c * 4] * m.m[c * 4] + m.m[c * 4 + 1] * m.m[c * 4 + 1] + m.m[c * 4 + 2] * m.m[c * 4 + 2])); return r; } // largest scale
static bool inView(const DrawItem& i, const M4& vp) { if (i.origin || i.d->mesh.skinned) return true; float c[3]; xform(i.m, i.d->ctr, c); float r = reach(i.m) * i.d->rad; for (int a = 0; a < 2; a++) for (int s = -1; s <= 1; s += 2) { float n[4]; for (int k = 0; k < 4; k++) n[k] = vp.m[k * 4 + 3] + s * vp.m[k * 4 + a]; float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (n[0] * c[0] + n[1] * c[1] + n[2] * c[2] + n[3] < -r * l) return false; } return true; }
void App::renderScene(int w, int h) {
    rt.resize(w, h); float cp = cosf(cam.pitch), f[3] = { sinf(cam.yaw) * cp, sinf(cam.pitch), cosf(cam.yaw) * cp }; for (int k = 0; k < 3; k++) eye[k] = cam.tgt[k] + f[k] * cam.dist;
    float R[3] = { cosf(cam.yaw), 0, -sinf(cam.yaw) }, U[3] = { f[1] * R[2] - f[2] * R[1], f[2] * R[0] - f[0] * R[2], f[0] * R[1] - f[1] * R[0] }; M4 v = ident(); for (int k = 0; k < 3; k++) { v.m[k * 4] = R[k]; v.m[k * 4 + 1] = U[k]; v.m[k * 4 + 2] = f[k]; }
    for (int i = 0; i < 3; i++) v.m[12 + i] = -(v.m[i] * eye[0] + v.m[4 + i] * eye[1] + v.m[8 + i] * eye[2]); float fov = .7f, zn = std::max(cam.dist * .01f, .001f), zf = cam.dist * 60 + 50; items = drawItems(); bool anyScene = false; for (auto& d : docs) anyScene |= d->kind == Kind::Scene && d->visible; { M4 cw; if (throughCamera(cw, fov)) { v = ident(); for (int k = 0; k < 3; k++) { v.m[k * 4] = -cw.m[k]; v.m[k * 4 + 1] = cw.m[4 + k]; v.m[k * 4 + 2] = -cw.m[8 + k]; eye[k] = cw.m[12 + k]; } for (int i = 0; i < 3; i++) v.m[12 + i] = -(v.m[i] * eye[0] + v.m[4 + i] * eye[1] + v.m[8 + i] * eye[2]); cam.dist = 3; for (int k = 0; k < 3; k++) cam.tgt[k] = eye[k] + cw.m[8 + k] * 3; cam.pitch = asinf(std::max(-1.f, std::min(1.f, -cw.m[9]))); cam.yaw = atan2f(-cw.m[8], -cw.m[10]); zn = .05f; } }
    for (auto& i : items) { Doc& d = *i.d; if (d.rad < 0) { float lo[3] = { 9e9f, 9e9f, 9e9f }, hi[3] = { -9e9f, -9e9f, -9e9f }; for (auto& q : d.mesh.verts) for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], q.p[k]); hi[k] = std::max(hi[k], q.p[k]); } d.rad = 0; if (lo[0] <= hi[0]) { for (int k = 0; k < 3; k++) { d.ctr[k] = (lo[k] + hi[k]) / 2; d.rad += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4; } d.rad = sqrtf(d.rad); } else memset(d.ctr, 0, 12); } if (anyScene) { float c[3]; xform(i.m, d.ctr, c); zf = std::max(zf, sqrtf((c[0] - eye[0]) * (c[0] - eye[0]) + (c[1] - eye[1]) * (c[1] - eye[1]) + (c[2] - eye[2]) * (c[2] - eye[2])) + reach(i.m) * d.rad); } }
    viewM = v; projM = perspective(fov, (float)rt.w / rt.h, zn, std::isfinite(zf) ? zf : 1e5f); vp = projM * v;
    float sun[3] = { sinf(lightYaw * .01745f) * cosf(lightPitch * .01745f), sinf(lightPitch * .01745f), cosf(lightYaw * .01745f) * cosf(lightPitch * .01745f) }, texel = 0; static ShadowMap sm; M4 svp = ident(); Doc* pv = active(); bool cast = gb && gbShadow && !view && !(pv && pv->kind == Kind::Prop && meshDoc() == pv) && flat.id;
    if (cast) { // what the key light sees, fitted around the visible meshes
        float lo[3] = { 9e9f, 9e9f, 9e9f }, hi[3] = { -9e9f, -9e9f, -9e9f }, ct[3], rad = 0; for (auto& i : items) if (i.origin) { for (auto& q : i.d->posed) for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], q.p[k]); hi[k] = std::max(hi[k], q.p[k]); } } if (anyScene) for (int k = 0; k < 3; k++) { float r = std::min(60.f, std::max(6.f, cam.dist * 1.5f)); lo[k] = cam.tgt[k] - r; hi[k] = cam.tgt[k] + r; } /* a whole set is too large for one map, so shadows cover what is around the point in view */ cast = lo[0] <= hi[0]; for (int k = 0; k < 3; k++) { ct[k] = (lo[k] + hi[k]) / 2; rad += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4; } rad = std::max(sqrtf(rad), .01f) * 1.02f; if (!std::isfinite(rad)) cast = false;
        if (cast) { float X[3] = { cosf(lightYaw * .01745f), 0, -sinf(lightYaw * .01745f) }, Y[3] = { sun[1] * X[2] - sun[2] * X[1], sun[2] * X[0] - sun[0] * X[2], sun[0] * X[1] - sun[1] * X[0] }; texel = 2 * rad / 2048; const float* ax[3] = { X, Y, sun }; for (int i = 0; i < 3; i++) { float t = 0, sg = i == 2 ? -1.f : 1.f; for (int k = 0; k < 3; k++) { svp.m[k * 4 + i] = sg * ax[i][k] / rad; t += ax[i][k] * ct[k]; } svp.m[12 + i] = -sg * t / rad; }
            sm.begin(); glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(1); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL); glClear(GL_DEPTH_BUFFER_BIT); glUseProgram(flat.id); glUniformMatrix4fv(flat.at("u_viewproj"), 1, 0, svp.m);
            for (auto& it : items) if (Doc* d = it.d; !d->mesh.lods.empty()) { glUniformMatrix4fv(flat.at("u_model"), 1, 0, it.m.m); glBindVertexArray(d->gm.vao); for (auto& b : d->mesh.lods[std::min<size_t>(lod, d->mesh.lods.size() - 1)].batches) if ((u64)b.start + b.count <= d->mesh.idx.size() && d->shown(b.material) && !seeThrough(*d, b.material)) glDrawElements(GL_TRIANGLES, b.count, GL_UNSIGNED_INT, (void*)(size_t)(b.start * 4)); } glBindVertexArray(0); } }
    rt.begin(); glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glDepthMask(1); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL); glFrontFace(GL_CCW); glClearColor(bg[0], bg[1], bg[2], 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (!shaders[0]->prog.id) { rt.end(); return; }
    float ly = lightYaw * .01745f, lp = lightPitch * .01745f, key[3] = { sinf(ly) * cosf(lp), sinf(lp), cosf(ly) * cosf(lp) }; u64 boneName = 0; if (auto* s = skelDoc()) if (joint >= 0 && joint < (int)s->skel.j.size()) boneName = s->skel.j[joint].name;
    const M4 idm = ident(); const M4* cur = &idm; bool itemHot = false; auto common = [&](Program& p, Doc* d) { glUseProgram(p.id); { GLint ml = p.at("u_model"); if (ml >= 0) glUniformMatrix4fv(ml, 1, 0, cur->m); M4 all = ml < 0 && cur != &idm ? vp * *cur : vp; glUniformMatrix4fv(p.at("u_viewproj"), 1, 0, all.m); } /* shaders saved by older versions have no u_model */ glUniform3fv(p.at("u_eye"), 1, eye); glUniform3fv(p.at("u_key_dir"), 1, key); { float c[3] = { keyInt, keyInt * .96f, keyInt * .9f }; glUniform3fv(p.at("u_key_color"), 1, c); float r[3] = { rimInt * .8f, rimInt * .9f, rimInt }; glUniform3fv(p.at("u_rim_color"), 1, r); float s[3] = { amb * .9f, amb, amb * 1.1f }; glUniform3fv(p.at("u_sky"), 1, s); float g[3] = { amb * .4f, amb * .36f, amb * .32f }; glUniform3fv(p.at("u_ground"), 1, g); }
        glUniform1i(p.at("u_view"), view); glUniform1i(p.at("u_no_data"), d && d->kind == Kind::Mesh && !hasViewData(*d, view)); glUniform1i(p.at("u_gb"), gb); glUniform1i(p.at("u_gb_shadow"), cast); glUniform1f(p.at("u_gb_threshold"), gbThreshold); glUniform1f(p.at("u_gb_softness"), gbSoft); glUniform1f(p.at("u_gb_alpha"), gbAlpha); glUniform1f(p.at("u_gb_near"), gbNear); glUniform1f(p.at("u_gb_far"), gbFar); glUniform1i(p.at("u_shadow"), 15); glUniform1f(p.at("u_shadow_texel"), texel); glUniformMatrix4fv(p.at("u_shadow_vp"), 1, 0, svp.m); if (cast) { glActiveTexture(GL_TEXTURE15); glBindTexture(GL_TEXTURE_2D, sm.tex); glActiveTexture(GL_TEXTURE0); } glUniform1i(p.at("u_detail_uv"), detailUV); glUniform1i(p.at("u_bands"), bands); glUniform1f(p.at("u_detail_strength"), detail); glUniform1f(p.at("u_exposure"), exposure); glUniform1f(p.at("u_line_scale"), lineScale); glUniform1i(p.at("u_two_sided"), !cull);
        int b = -1; if (d) for (size_t i = 0; i < d->mesh.bones.size(); i++) if (d->mesh.bones[i] == boneName && boneName) b = (int)i; glUniform1i(p.at("u_bone"), b); };
    double now = ImGui::GetTime(); auto drawPart = [&](Doc* d, int mi, GpuMesh& gm, u32 start, u32 count, int pass) { // 0 opaque + cutout, 1 blended, 2 outline
        PropSet* ps = d->material(mi); static PropSet none; if (!ps) ps = &none; bool have = false, blend = seeThrough(*d, mi, &have);
        if (pass == 1 && !blend) return; if (pass == 2 && blend) return;
        if (blend && !view && !have) return; // hair cards are solid blocks without their alpha
       
        ShaderSlot* s = pass == 2 ? shaders[1].get() : shaderFor(*ps); if (!s->prog.id) return; common(s->prog, d); bindMaterial(s->prog, *ps); glUniform1i(s->prog.at("u_alpha_test"), blend && pass == 0); glUniform1i(s->prog.at("u_blend"), pass == 1); bool hot = (d == active() && mi == d->mat) || itemHot; float fl = hot ? std::max(0.f, .55f - (float)(now - flash)) : 0; glUniform1f(s->prog.at("u_highlight"), fl); glUniform3fv(s->prog.at("u_clay"), 1, clay);
        glBindVertexArray(gm.vao); glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, (void*)(size_t)(start * 4)); };
    Doc* act = active(); bool ball = act && act->kind == Kind::Prop && meshDoc() == act;
    for (int pass : { 2, 0, 1 }) {
        if (pass == 2 && (!outline || view)) continue; if (pass == 1 && view) continue;
        if (pass == 2) { glEnable(GL_CULL_FACE); glCullFace(GL_FRONT); } else if (cull) { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); } else glDisable(GL_CULL_FACE);
        if (pass == 1) { glEnable(GL_BLEND); glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(0); } // the picture itself stays fully opaque
        if (ball) drawPart(act, 0, sphere, 0, (u32)sphereIdx, pass);
        else for (auto& it : items) if (Doc* d = it.d; !d->mesh.lods.empty() && (!anyScene || inView(it, vp))) { cur = it.origin ? &idm : &it.m; itemHot = it.scene && it.scene == act && it.scene->sv.sel == it.agent; auto& L = d->mesh.lods[std::min<size_t>(lod, d->mesh.lods.size() - 1)]; for (auto& b : L.batches) if ((u64)b.start + b.count <= d->mesh.idx.size() && d->shown(b.material)) drawPart(d, b.material, d->gm, b.start, b.count, pass); } cur = &idm; itemHot = false;
        glDisable(GL_BLEND); glDepthMask(1);
        if (pass == 0 && grid && !ball) { bool any = skelDoc() != nullptr || anyScene || !items.empty(); if (any) drawGrid([&](const float* c) { common(flat, nullptr); glUniform4fv(flat.at("u_flat"), 1, c); }); }
    }
    if (wire) { if (cull) { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); } else glDisable(GL_CULL_FACE); glPolygonMode(GL_FRONT_AND_BACK, GL_LINE); glEnable(GL_POLYGON_OFFSET_LINE); glPolygonOffset(-1, -1); glEnable(GL_BLEND); glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); for (auto& it : items) if (Doc* d = it.d; !d->mesh.lods.empty() && !ball && (!anyScene || inView(it, vp))) { cur = it.origin ? &idm : &it.m; common(flat, d); float c[4] = { .95f, .6f, .25f, .45f }; glUniform4fv(flat.at("u_flat"), 1, c); glBindVertexArray(d->gm.vao); for (auto& b : d->mesh.lods[std::min<size_t>(lod, d->mesh.lods.size() - 1)].batches) if ((u64)b.start + b.count <= d->mesh.idx.size() && d->shown(b.material)) glDrawElements(GL_TRIANGLES, b.count, GL_UNSIGNED_INT, (void*)(size_t)(b.start * 4)); } glPolygonMode(GL_FRONT_AND_BACK, GL_FILL); glDisable(GL_POLYGON_OFFSET_LINE); glDisable(GL_BLEND); }
    glBindVertexArray(0); glUseProgram(0); rt.end();
}
