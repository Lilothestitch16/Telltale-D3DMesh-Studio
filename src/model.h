// Interchange model: FBX, Collada, glTF and GLB reading and writing. Y up, right-handed, metres; UVs use the game's top-left origin.
#pragma once
#include "core.h"
#include <array>
struct Mat { double m[16]; }; // column-major
Mat matIdent(); Mat matMul(const Mat& a, const Mat& b); Mat matInv(const Mat& a); Mat matTRS(const double t[3], const double q[4], const double s[3]); void matPoint(const Mat& a, const double p[3], double o[3]); void matDir(const Mat& a, const double p[3], double o[3]); double matDet(const Mat& a);
struct ModelVert { float p[3] = {}, n[3] = {}, t[4] = {}, uv[4][2] = {}; u8 c[2][4] = { { 255, 255, 255, 255 }, { 255, 255, 255, 255 } }; int b[4] = {}; float w[4] = {}; };
struct ModelMesh { std::string name; std::vector<ModelVert> v; std::vector<u32> idx; std::vector<int> triMat; std::vector<int> mats; std::vector<std::string> bones; // v[].b indexes bones, triMat indexes Model::mats
    int uvLayers = 0, colors = 0; bool normals = false, tangents = false, skinned = false; std::vector<std::string> uvNames; };
struct ModelBone { std::string name; int parent = -1; float pos[3] = {}, rot[4] = { 0, 0, 0, 1 }; };
struct ModelImage { std::string name; Bytes png; };
struct ModelMat { std::string name; int color = -1, normal = -1; bool alpha = false, hidden = false; /* see-through layer whose texture is not available */ float gloss = .17f;
    int spec = -1, detail = -1, detailUV = 0; bool detailSdf = false, specSrgb = false, glossMap = true; float diffuseColor[3] = { 1, 1, 1 }, detailColor[3] = {}, specColor[3] = { 1, 1, 1 }, glossScale = 1, hue = 0, sat = 0, tone = 0, toneColor[3] = { 1, 1, 1 }; /* for the MMD shader */ };
struct ModelFx { bool on = false, gb = false; float gbThreshold = .22f, gbSoft = .05f, gbAlpha = 1, gbNear = 50, gbFar = 100, detail = 1, exposure = 1, key[3] = { 2.2f, 2.1f, 2 }, rim[3] = {}, sky[3] = { .5f, .5f, .5f }, ground[3] = { .2f, .2f, .2f }; };
struct ModelAnim { std::string name; std::vector<float> time; std::vector<ModelBone> pose; /* time.size() rows of bones.size() parent-relative transforms */ };
struct Model { ModelFx fx; bool pmxNames = true; std::vector<ModelAnim> anims; std::vector<ModelBone> bones; std::vector<ModelMesh> meshes; std::vector<ModelMat> mats; std::vector<ModelImage> images; std::vector<std::string> notes; };
void exportModel(const Model& m, const fs::path& p); // chosen by extension: .fbx .dae .gltf .glb .pmx
void writePmx(const Model& m, const fs::path& p); void scaleModel(Model& m, float s);
Model importModel(const fs::path& p);

struct ImportOptions { float scale = 1; bool flipV = false, recalcNormals = false, weightsFromOriginal = false; std::vector<char> use; std::vector<int> matMap; /* Model::mats -> mesh material, -1 skips */ };
struct ImportReport { size_t verts = 0, tris = 0, skipped = 0; int newBones = 0; std::vector<std::string> notes; };
ImportReport applyModel(Mesh& target, const Model& m, const ImportOptions& o, const Skeleton* skel);
float suggestScale(const Model& m, const Mesh& target, const std::vector<char>& use); // catches files saved in centimetres, inches and so on
std::string importName(std::string s); // drops ".001" style suffixes
// Adds a game mesh to an interchange model. matNames are the display names used to match materials on the way back.
void addMesh(Model& m, const Mesh& mesh, const std::string& name, const std::vector<int>& mats, const Skeleton* skel, bool colors);
