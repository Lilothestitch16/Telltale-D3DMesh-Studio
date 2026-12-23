#include "render.h"
#include <algorithm>
#include <cmath>
#include "../stb/stb_image.h"
#define X(t, n) t p_##n;
GL_FUNCS(X)
#undef X
#ifndef GL_COMPRESSED_RGBA_BPTC_UNORM
#define GL_COMPRESSED_RGBA_BPTC_UNORM 0x8E8C
#define GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM 0x8E8D
#define GL_COMPRESSED_RGB_BPTC_UNSIGNED_FLOAT 0x8E8F
#endif
bool loadGL() {
    bool ok = true;
#define X(t, n) p_##n = (t)(void*)wglGetProcAddress(#n); if (!p_##n) ok = false;
    GL_FUNCS(X)
#undef X
    return ok;
}
M4 ident() { M4 r{}; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1; return r; }
M4 operator*(const M4& a, const M4& b) { M4 r; for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++) { float s = 0; for (int k = 0; k < 4; k++) s += a.m[k * 4 + i] * b.m[c * 4 + k]; r.m[c * 4 + i] = s; } return r; }
M4 trs(const float p[3], const float q0[4]) {
    float l = sqrtf(q0[0] * q0[0] + q0[1] * q0[1] + q0[2] * q0[2] + q0[3] * q0[3]); float x = 0, y = 0, z = 0, w = 1; if (l > 1e-8f) { x = q0[0] / l; y = q0[1] / l; z = q0[2] / l; w = q0[3] / l; }
    return M4{ { 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0, 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0, 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0, p[0], p[1], p[2], 1 } };
}
M4 inverseRigid(const M4& a) { M4 r = ident(); for (int c = 0; c < 3; c++) for (int i = 0; i < 3; i++) r.m[c * 4 + i] = a.m[i * 4 + c]; for (int i = 0; i < 3; i++) r.m[12 + i] = -(r.m[i] * a.m[12] + r.m[4 + i] * a.m[13] + r.m[8 + i] * a.m[14]); return r; }
void xform(const M4& m, const float p[3], float o[3]) { float t[3]; for (int i = 0; i < 3; i++) t[i] = m.m[i] * p[0] + m.m[4 + i] * p[1] + m.m[8 + i] * p[2] + m.m[12 + i]; memcpy(o, t, 12); }
void quatMul(const float a[4], const float b[4], float o[4]) { float r[4] = { a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2] }; memcpy(o, r, 16); }
void quatFromEuler(const float d[3], float o[4]) { float q[4] = { 0, 0, 0, 1 }; for (int i = 2; i >= 0; i--) { float h = d[i] * 3.14159265f / 360, a[4] = { 0, 0, 0, cosf(h) }; a[i] = sinf(h); quatMul(q, a, q); } memcpy(o, q, 16); }

// ---------------------------------------------------------------- textures
static GLuint newTex(int maxMip) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, maxMip > 0 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, maxMip); glTexParameterf(GL_TEXTURE_2D, 0x84FE /*anisotropy*/, 8.f); glGetError(); return t;
}
GpuTex uploadTexture(Texture& t) {
    static int serial = 0; GpuTex g; g.serial = ++serial; g.w = t.w; g.h = t.h; bool srgb = t.gamma == 1; GLenum in = 0, fmt = 0;
    switch (t.format) {
    case 0: in = srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8; fmt = GL_BGRA; break; case 10: in = srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8; fmt = GL_RGBA; break;
    case 16: case 17: in = GL_R8; fmt = GL_RED; break;
    case 64: in = srgb ? GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT : GL_COMPRESSED_RGBA_S3TC_DXT1_EXT; break; case 65: in = srgb ? GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT : GL_COMPRESSED_RGBA_S3TC_DXT3_EXT; break;
    case 66: in = srgb ? GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT; break; case 67: in = GL_COMPRESSED_RED_RGTC1; break; case 68: in = GL_COMPRESSED_RG_RGTC2; break;
    case 70: in = GL_COMPRESSED_RGB_BPTC_UNSIGNED_FLOAT; break; case 71: in = srgb ? GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM : GL_COMPRESSED_RGBA_BPTC_UNORM; break;
    default: g.error = "Surface format " + std::to_string(t.format) + " is not supported."; g.missing = true; return g; }
    std::map<u32, const Texture::Region*> mips; for (auto& r : t.regions) if (r.face == 0) mips.emplace(r.mip, &r);
    int top = 0; while (mips.count(top)) top++; if (!top) { g.error = "The texture has no usable image data."; g.missing = true; return g; }
    // every mip must hold as many bytes as its size and format require
    auto required = [&](u32 m) { size_t w = std::max(1u, t.w >> m), h = std::max(1u, t.h >> m); if (fmt) return w * h * (fmt == GL_RED ? 1 : 4); return ((w + 3) / 4) * ((h + 3) / 4) * (t.format == 64 || t.format == 67 ? 8 : 16); };
    for (int m = 0; m < top; m++) if (mips[m]->size < required(m)) { if (!m) { g.error = "The texture's image data is shorter than its size requires."; g.missing = true; return g; } top = m; break; }
    g.id = newTex(top - 1);
    for (int m = 0; m < top; m++) { int w = std::max(1u, t.w >> m), h = std::max(1u, t.h >> m); const u8* p = t.file.data() + mips[m]->off; glPixelStorei(GL_UNPACK_ALIGNMENT, fmt == GL_RED && mips[m]->size >= (size_t)((w + 3) & ~3) * h ? 4 : 1); // small one-channel levels have padded rows
        if (fmt) glTexImage2D(GL_TEXTURE_2D, m, in, w, h, 0, fmt, GL_UNSIGNED_BYTE, p); else glCompressedTexImage2D(GL_TEXTURE_2D, m, in, w, h, 0, (GLsizei)required(m), p); }
    if (GLenum e = glGetError()) { char b[80]; snprintf(b, sizeof b, "The graphics driver rejected this texture (0x%x).", e); g.error = b; }
    if (t.format == 16 || t.format == 17 || t.format == 67) { GLint s[4] = { GL_RED, GL_RED, GL_RED, GL_RED }; if (t.format == 16) s[0] = s[1] = s[2] = GL_ZERO; // A8 is alpha only: its colour reads as black
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, s); }
    g.alpha = t.alphaMode == 1 || t.alphaMode == 2; g.sdf = t.type == 0xB || t.type == 0x1D || t.type == 0x1E; g.normalAG = false;
    { // channel order the engine asks for; packed normal maps (stored 1,z,y,x) arrive in the shader as x,y,z
        const u8* z = t.swizzle; bool plain = z[0] == 0 && z[1] == 1 && z[2] == 2 && z[3] == 3; static const GLint ch[6] = { GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA, GL_ZERO, GL_ONE };
        if (!plain && std::max({ z[0], z[1], z[2], z[3] }) < 6) { GLint q[4] = { ch[z[0]], ch[z[1]], ch[z[2]], ch[z[3]] }; glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, q); }
        else if (t.format == 66) g.normalAG = true; // unswizzled BC3 normal map: x in alpha, y in green
    }
    g.info = std::to_string(t.w) + " x " + std::to_string(t.h) + "  " + surfaceFormatName(t.format) + (srgb ? " sRGB" : "") + "  " + std::to_string(top) + " mips"; return g;
}
GpuTex solidTexture(u8 r, u8 g, u8 b) { GpuTex t; t.w = t.h = 1; t.id = newTex(0); u8 p[4] = { r, g, b, 255 }; glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, p); return t; }
GpuTex loadImageFile(const fs::path& p) {
    Bytes f = readFile(p); Texture d; if (ddsRead(f, d)) { auto g = uploadTexture(d); g.path = p; return g; }
    int w, h, n; u8* px = stbi_load_from_memory(f.data(), (int)f.size(), &w, &h, &n, 4); if (!px) throw ParseError("Unrecognised image format.");
    std::string s = lower(p.stem().string()); bool data = s.find("_nm") != std::string::npos || s.find("_detail") != std::string::npos || s.find("_spec") != std::string::npos;
    GpuTex g; g.w = w; g.h = h; g.id = newTex(12); glTexImage2D(GL_TEXTURE_2D, 0, data ? GL_RGBA8 : GL_SRGB8_ALPHA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px); glGenerateMipmap(GL_TEXTURE_2D); stbi_image_free(px);
    g.path = p; g.info = std::to_string(w) + " x " + std::to_string(h) + "  image file"; return g;
}

// ---------------------------------------------------------------- programs
u64 uniformKey(const std::string& u) {
    std::string s; if (u.compare(0, 2, "m_") == 0 || u.compare(0, 2, "t_") == 0) s = u.substr(2); else if (u.compare(0, 4, "has_") == 0) s = u.substr(4); else return 0;
    if (s.size() == 17 && s[0] == 'x' && s.find_first_not_of("0123456789abcdef", 1) == std::string::npos) return strtoull(s.c_str() + 1, nullptr, 16);
    for (auto& c : s) if (c == '_') c = ' '; return crc64("Material - " + s);
}
Program::~Program() { if (id) glDeleteProgram(id); }
bool Program::build(const std::string& vs, const std::string& fs) {
    error.clear(); GLuint p = glCreateProgram(), sh[2]; const std::string* src[2] = { &vs, &fs }; bool ok = true;
    for (int i = 0; i < 2; i++) { sh[i] = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER); const char* s = src[i]->c_str(); glShaderSource(sh[i], 1, &s, nullptr); glCompileShader(sh[i]); GLint r; glGetShaderiv(sh[i], GL_COMPILE_STATUS, &r);
        if (!r) { char b[4096]; b[0] = 0; glGetShaderInfoLog(sh[i], sizeof b, nullptr, b); error += std::string(i ? "Fragment shader:\n" : "Vertex shader:\n") + b; ok = false; } glAttachShader(p, sh[i]); }
    if (ok) { const char* at[] = { "a_pos", "a_normal", "a_tangent", "a_uv0", "a_uv1", "a_color0", "a_color1", "a_weights", "a_bones", "a_uv2", "a_uv3" }; for (int i = 0; i < 11; i++) glBindAttribLocation(p, i, at[i]);
        glLinkProgram(p); GLint r; glGetProgramiv(p, GL_LINK_STATUS, &r); if (!r) { char b[4096]; b[0] = 0; glGetProgramInfoLog(p, sizeof b, nullptr, b); error = std::string("Link:\n") + b; ok = false; } }
    glDeleteShader(sh[0]); glDeleteShader(sh[1]); if (!ok) { glDeleteProgram(p); return false; } // the previous program stays active
    if (id) glDeleteProgram(id); id = p; u.clear(); GLint n = 0; glGetProgramiv(p, GL_ACTIVE_UNIFORMS, &n);
    for (int i = 0; i < n; i++) { char b[256]; GLint sz; Uniform x{}; glGetActiveUniform(p, i, sizeof b, nullptr, &sz, &x.type, b); x.name = b; x.loc = glGetUniformLocation(p, b); x.key = uniformKey(x.name); if (x.key && x.name[0] == 'm') glGetUniformfv(p, x.loc, x.def); u.push_back(x); }
    return true;
}

// ---------------------------------------------------------------- buffers
void GpuMesh::upload(const std::vector<Vertex>& v, const std::vector<u32>& ix) {
    if (!vao) { glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glGenBuffers(1, &ibo); } nv = v.size(); glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vertex), v.data(), GL_DYNAMIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 4, ix.data(), GL_STATIC_DRAW);
    auto a = [&](int i, int n, GLenum t, GLboolean nm, size_t o) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, n, t, nm, sizeof(Vertex), (void*)o); };
    a(0, 3, GL_FLOAT, 0, offsetof(Vertex, p)); a(1, 3, GL_FLOAT, 0, offsetof(Vertex, n)); a(2, 4, GL_FLOAT, 0, offsetof(Vertex, t)); a(3, 2, GL_FLOAT, 0, offsetof(Vertex, uv)); a(4, 2, GL_FLOAT, 0, offsetof(Vertex, uv) + 8);
    a(5, 4, GL_UNSIGNED_BYTE, 1, offsetof(Vertex, c)); a(6, 4, GL_UNSIGNED_BYTE, 1, offsetof(Vertex, c) + 4); a(7, 4, GL_FLOAT, 0, offsetof(Vertex, bw)); a(8, 4, GL_UNSIGNED_BYTE, 0, offsetof(Vertex, bi)); a(9, 2, GL_FLOAT, 0, offsetof(Vertex, uv) + 16); a(10, 2, GL_FLOAT, 0, offsetof(Vertex, uv) + 24); glBindVertexArray(0);
}
void GpuMesh::update(const std::vector<Vertex>& v) { glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferSubData(GL_ARRAY_BUFFER, 0, v.size() * sizeof(Vertex), v.data()); }
void GpuMesh::free() { if (vao) { glDeleteVertexArrays(1, &vao); glDeleteBuffers(1, &vbo); glDeleteBuffers(1, &ibo); } vao = vbo = ibo = 0; }
void Target::resize(int W, int H) {
    W = std::max(W, 8); H = std::max(H, 8); if (W == w && H == h) return; w = W; h = H;
    if (!fbo) { glGenFramebuffers(1, &fbo); glGenFramebuffers(1, &rfbo); glGenTextures(1, &tex); glGenRenderbuffers(1, &color); glGenRenderbuffers(1, &depth); }
    GLint ms = 0; glGetIntegerv(GL_MAX_SAMPLES, &ms); ms = std::min(ms, 4);
    glBindRenderbuffer(GL_RENDERBUFFER, color); glRenderbufferStorageMultisample(GL_RENDERBUFFER, ms, GL_RGBA8, w, h); glBindRenderbuffer(GL_RENDERBUFFER, depth); glRenderbufferStorageMultisample(GL_RENDERBUFFER, ms, GL_DEPTH_COMPONENT24, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    glBindTexture(GL_TEXTURE_2D, tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, rfbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0); glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
void ShadowMap::begin() {
    if (!fbo) { glGenFramebuffers(1, &fbo); glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, N, N, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr); for (GLenum k : { GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER }) glTexParameteri(GL_TEXTURE_2D, k, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, 0x884C, 0x884E); /* compare on lookup, for smooth edges */ for (GLenum k : { GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T }) glTexParameteri(GL_TEXTURE_2D, k, 0x812F);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tex, 0); glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); }
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, N, N);
}
void Target::begin() { glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, w, h); }
void Target::end() { glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, rfbo); glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST); glBindFramebuffer(GL_FRAMEBUFFER, 0); }
