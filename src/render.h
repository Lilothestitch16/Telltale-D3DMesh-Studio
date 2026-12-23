// Renderer: textures, live-editable GLSL programs, and a scene drawn into an offscreen target.
#pragma once
#include "gl.h"
#include "core.h"
#include <map>

struct M4 { float m[16]; };                       // column-major
M4 operator*(const M4& a, const M4& b); M4 ident(); M4 trs(const float p[3], const float q[4]); M4 inverseRigid(const M4& a);
void xform(const M4& m, const float p[3], float o[3]); // point
void quatMul(const float a[4], const float b[4], float o[4]); void quatFromEuler(const float degXYZ[3], float o[4]);

struct GpuTex { GLuint id = 0; int serial = 0; int w = 0, h = 0; bool missing = false, sdf = false, normalAG = false, alpha = false; std::string info, error; fs::path path; };
GpuTex uploadTexture(Texture& t); GpuTex solidTexture(u8 r, u8 g, u8 b); GpuTex loadImageFile(const fs::path& p);

struct Uniform { std::string name; GLint loc; GLenum type; u64 key; float def[4]; };
struct Program { GLuint id = 0; std::string error; std::vector<Uniform> u; bool build(const std::string& vs, const std::string& fs); ~Program(); GLint at(const char* n) const { return glGetUniformLocation(id, n); } };
// "m_diffuse_color" and "t_diffuse_texture" -> the hash of "Material - Diffuse Color" / "... Texture"; "m_x<16 hex>" addresses a raw hash
u64 uniformKey(const std::string& uniform);

struct GpuMesh { GLuint vao = 0, vbo = 0, ibo = 0; size_t nv = 0; void upload(const std::vector<Vertex>& v, const std::vector<u32>& idx); void update(const std::vector<Vertex>& v); void free(); };
struct ShadowMap { GLuint fbo = 0, tex = 0; static const int N = 4096; void begin(); };
struct Target { GLuint fbo = 0, rfbo = 0, tex = 0, color = 0, depth = 0; int w = 0, h = 0; void resize(int w, int h); void begin(); void end(); };
extern const char *SRC_VERT, *SRC_FRAG, *SRC_LINE_VERT, *SRC_LINE_FRAG, *SRC_FLAT_FRAG;
