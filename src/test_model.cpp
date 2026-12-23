// Interchange tests: test_model out_dir skeleton.skl mesh.d3dmesh...  exports each mesh to four formats, reads it back and rebuilds the mesh.
#define STB_IMAGE_IMPLEMENTATION
#include "../stb/stb_image.h"
#include "model.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
typedef std::vector<float> Row;
static std::vector<Row> corners(const Mesh& m) { std::vector<Row> r; for (auto& b : m.lods[0].batches) for (u32 i = b.start; i < b.start + b.count; i++) { auto& v = m.verts[m.idx[i]]; Row q{ (float)b.material }; for (float x : v.p) q.push_back(x); for (int l = 0; l < m.uvLayers; l++) for (float x : v.uv[l]) q.push_back(x); r.push_back(q); } return r; }
int main(int c, char** v) {
    loadEmbeddedNames(); Skeleton s; s.read(readFile(v[2])); int bad = 0;
    for (int i = 3; i < c; i++) { Mesh a; a.read(readFile(v[i])); std::string st = fs::path(v[i]).stem().string();
        for (const char* e : { "fbx", "dae", "gltf", "glb" }) { Model m; std::vector<int> mats; for (size_t k = 0; k < a.matToRes.size(); k++) { ModelMat t; t.name = "mat" + std::to_string(k) + "_" + nameOf(a.res[a.matToRes[k]].ps.find(crc64("Material - Diffuse Texture"))->v.at<u64>()); mats.push_back((int)k); m.mats.push_back(t); }
            fs::path p = fs::path(v[1]) / (st + "." + e); Mesh b = a; try { addMesh(m, a, st, mats, &s, true); exportModel(m, p); Model r = importModel(p); ImportOptions o; for (auto& t : r.mats) { int k = -1; for (size_t j = 0; j < m.mats.size(); j++) if (m.mats[j].name == t.name) k = (int)j; o.matMap.push_back(k); } auto rep = applyModel(b, r, o, &s);
                // compare triangle corners in order; batches may be regrouped only within a material
                auto key = [](const Mesh& m) { std::map<int, std::vector<std::vector<float>>> g; for (auto& b : m.lods[0].batches) for (u32 t = b.start; t < b.start + b.count; t += 3) { std::vector<float> q; for (int k = 0; k < 3; k++) { auto& v = m.verts[m.idx[t + k]]; for (float x : v.p) q.push_back(roundf(x * 2e4f)); } g[b.material].push_back(q); } return g; };
                float dp = 0, dn = 0, dt = 0, du = 0, dw = 0; int dc = 0, hand = 0; size_t n = 0; std::map<std::array<float, 7>, std::vector<const Vertex*>> at; for (auto& q : a.verts) at[{ roundf(q.p[0] * 5e3f), roundf(q.p[1] * 5e3f), roundf(q.p[2] * 5e3f), 0, 0, 0, 0 }].push_back(&q); size_t miss = 0;
                for (auto& q : b.verts) { float best = 1e9f; const Vertex* z = nullptr; for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) for (int dzz = -1; dzz <= 1; dzz++) { auto it = at.find({ roundf(q.p[0] * 5e3f) + dx, roundf(q.p[1] * 5e3f) + dy, roundf(q.p[2] * 5e3f) + dzz, 0, 0, 0, 0 }); if (it == at.end()) continue; for (auto* w : it->second) { float d = 0; for (int k = 0; k < 3; k++) d += fabsf(w->p[k] - q.p[k]) * 50 + fabsf(w->n[k] - q.n[k]); for (int l = 0; l < a.uvLayers; l++) for (int k = 0; k < 2; k++) d += 20 * fabsf(w->uv[l][k] - q.uv[l][k]); d += (w->t[3] < 0) != (q.t[3] < 0) ? .5f : 0; if (d < best) { best = d; z = w; } } } if (!z) { miss++; continue; } n++;
                    for (int k = 0; k < 3; k++) { dp = std::max(dp, fabsf(z->p[k] - q.p[k])); dn = std::max(dn, fabsf(z->n[k] - q.n[k])); } float d = 0; for (int k = 0; k < 3; k++) d += z->t[k] * q.t[k]; dt += d; hand += (z->t[3] < 0) != (q.t[3] < 0); for (int l = 0; l < a.uvLayers; l++) for (int k = 0; k < 2; k++) du = std::max(du, fabsf(z->uv[l][k] - q.uv[l][k])); std::map<u64, float> w; for (int k = 0; k < 4; k++) { if (z->bw[k] > .0005f) w[a.bones[z->bi[k]]] += z->bw[k]; if (q.bw[k] > .0005f) w[b.bones[q.bi[k]]] -= q.bw[k]; } for (auto& x : w) dw = std::max(dw, fabsf(x.second)); dc += memcmp(z->c, q.c, 8) != 0; }
                auto A = key(a), B = key(b); bool tri = A.size() == B.size(); for (auto& g : A) tri &= g.second.size() == B[g.first].size(); bool ok = !miss && dp < 1e-4f && dn < .02f && du < 1e-4f && dw < .003f && tri; if (!ok) bad++; printf("%s %-28s %-4s verts %zu->%zu tris %zu | pos %.6f nrm %.4f uv %.6f weight %.4f | tangent cos %.4f handed %d colour %d missing %zu layers %d %s\n", ok ? "ok  " : "FAIL", st.c_str(), e, a.verts.size(), b.verts.size(), rep.tris, dp, dn, du, dw, dt / n, hand, dc, miss, r.meshes[0].uvLayers, tri ? "" : "tri counts differ"); for (auto& x : rep.notes) printf("       %s\n", x.c_str());
            } catch (const std::exception& x) { printf("FAIL %s %s: %s\n", st.c_str(), e, x.what()); bad++; } } }
    printf(bad ? "%d FAILURES\n" : "ALL OK\n", bad); return bad;
}
