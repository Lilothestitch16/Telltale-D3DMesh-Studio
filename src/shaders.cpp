// Built-in shaders. These re-create the look from the material parameters; they are not the game's own compiled programs.
extern const char *SRC_VERT, *SRC_FRAG, *SRC_LINE_VERT, *SRC_LINE_FRAG, *SRC_FLAT_FRAG;
const char* SRC_VERT = R"GLSL(#version 330 core
in vec3 a_pos; in vec3 a_normal; in vec4 a_tangent; in vec2 a_uv0; in vec2 a_uv1; in vec2 a_uv2; in vec2 a_uv3;
in vec4 a_color0; in vec4 a_color1; in vec4 a_weights; in vec4 a_bones;
uniform mat4 u_viewproj, u_model;    // u_model places the mesh in a scene
uniform int u_bone;              // joint highlighted in the "Bone weights" view
out vec3 v_pos; out vec3 v_normal; out vec4 v_tangent; out vec2 v_uv0; out vec2 v_uv1; out vec2 v_uv2; out vec2 v_uv3; out vec4 v_color0; out vec4 v_color1; out float v_weight;
void main() {
    v_pos = (u_model * vec4(a_pos, 1.0)).xyz; v_normal = mat3(u_model) * a_normal; v_tangent = vec4(mat3(u_model) * a_tangent.xyz, a_tangent.w);
    v_uv0 = a_uv0; v_uv1 = a_uv1; v_uv2 = a_uv2; v_uv3 = a_uv3; v_color0 = a_color0; v_color1 = a_color1;
    v_weight = 0.0; for (int i = 0; i < 4; i++) if (int(a_bones[i] + 0.5) == u_bone) v_weight += a_weights[i];
    gl_Position = u_viewproj * vec4(v_pos, 1.0);
}
)GLSL";
const char* SRC_FRAG = R"GLSL(#version 330 core
// Surface shader for The Telltale Definitive Series materials.
//
// Material values are filled in automatically by uniform name:
//   m_diffuse_color      ->  "Material - Diffuse Color"
//   t_diffuse_texture    ->  "Material - Diffuse Texture"   (has_diffuse_texture says if it is loaded)
//   m_x<16 hex digits>   ->  a key whose name is not known
// The value after "=" is used when neither the material nor its parent .prop sets the key.
in vec3 v_pos; in vec3 v_normal; in vec4 v_tangent; in vec2 v_uv0; in vec2 v_uv1; in vec2 v_uv2; in vec2 v_uv3; in vec4 v_color0; in vec4 v_color1; in float v_weight;
out vec4 o_color;

uniform sampler2D t_diffuse_texture;        uniform bool has_diffuse_texture;
uniform sampler2D t_normal_map_texture;     uniform bool has_normal_map_texture;
uniform sampler2D t_specular_map_texture;   uniform bool has_specular_map_texture;
uniform sampler2D t_detail_texture;         uniform bool has_detail_texture;
uniform sampler2D t_emissive_texture;       uniform bool has_emissive_texture;
uniform sampler2D t_damage_mask_1;          uniform bool has_damage_mask_1;
uniform sampler2D t_damage_mask_2;          uniform bool has_damage_mask_2;
uniform sampler2D t_x94a590de74b1f5c1;      uniform bool has_x94a590de74b1f5c1;   // damaged diffuse
uniform sampler2D t_x3f380050afd9f81f;      uniform bool has_x3f380050afd9f81f;   // damaged normal map
uniform sampler2D t_x62c4957578189f07;      uniform bool has_x62c4957578189f07;   // occlusion

uniform vec3  m_diffuse_color = vec3(1.0);
uniform vec3  m_specular_color = vec3(1.0);
uniform vec3  m_detail_color = vec3(0.0);
uniform vec3  m_emissive_tint = vec3(1.0);
uniform float m_emissive_intensity = 1.0;
uniform float m_gloss_intensity = 1.0;
uniform float m_ambient_occlusion_intensity = 1.0;
uniform float m_hue_shift = 0.0;
uniform float m_saturation_shift = 0.0;
uniform float m_tone_shift = 0.0;
uniform vec3  m_tone_shift_tint_color = vec3(1.0);
uniform bool  m_enable_normal_maps = true;
uniform bool  m_use_specular_map = true;
uniform bool  m_use_gloss_map = true;
uniform bool  m_use_ambient_occlusion = false;
uniform bool  m_use_emissive_texture = false;
uniform bool  m_hue_shift_enable = false;
uniform bool  m_saturation_shift_enable = false;
uniform bool  m_tone_shift_enable = false;
uniform float m_damage_state_0 = 0.0, m_damage_state_1 = 0.0, m_damage_state_2 = 0.0, m_damage_state_3 = 0.0;
uniform float m_damage_state_4 = 0.0, m_damage_state_5 = 0.0, m_damage_state_6 = 0.0, m_damage_state_7 = 0.0;

// Scene values set by the viewer
uniform vec3 u_eye, u_key_dir, u_key_color, u_rim_color, u_sky, u_ground, u_clay;
uniform int  u_view, u_detail_uv, u_bands;
uniform bool u_no_data;                                           // the mesh does not have the layer being inspected
uniform bool u_blend, u_alpha_test, u_normal_ag, u_detail_sdf, u_two_sided;
uniform float u_detail_strength, u_exposure, u_highlight;
uniform bool  u_gb, u_gb_shadow;                                  // "Graphic Black": light below the threshold turns to solid ink
uniform float u_gb_threshold, u_gb_softness, u_gb_alpha, u_gb_near, u_gb_far;
uniform sampler2DShadow u_shadow; uniform mat4 u_shadow_vp; uniform float u_shadow_texel;

vec3 toHsv(vec3 c) { vec4 K = vec4(0., -1./3., 2./3., -1.); vec4 p = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g)); vec4 q = mix(vec4(p.xyw, c.r), vec4(c.r, p.yzx), step(p.x, c.r)); float d = q.x - min(q.w, q.y); return vec3(abs(q.z + (q.w - q.y) / (6.*d + 1e-10)), d / (q.x + 1e-10), q.x); }
vec3 toRgb(vec3 c) { vec3 p = abs(fract(c.xxx + vec3(1., 2./3., 1./3.)) * 6. - 3.); return c.z * mix(vec3(1.), clamp(p - 1., 0., 1.), c.y); }
vec3 unpackNormal(vec4 t) { vec2 xy = (u_normal_ag ? t.ag : t.rg) * 2. - 1.; return vec3(xy, sqrt(max(0., 1. - dot(xy, xy)))); }
float band(float x) { return u_bands > 1 ? floor(x * float(u_bands) + 0.5) / float(u_bands) : x; }

// 1 = lit by the key light, 0 = something is in the way
float shadow(vec3 N, vec3 L) {
    float s = 0.; vec3 q = v_pos + N * u_shadow_texel * 2.5 + L * u_shadow_texel; vec4 p = u_shadow_vp * vec4(q, 1.); vec3 c = p.xyz * .5 + .5; if (any(lessThan(c, vec3(0.))) || any(greaterThan(c, vec3(1.)))) return 1.;
    vec2 t = 1. / vec2(textureSize(u_shadow, 0)); for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) s += texture(u_shadow, vec3(c.xy + vec2(x, y) * t, c.z - .0006)); return s / 25.;
}

void main() {
    // --- colour
    vec4 tex = has_diffuse_texture ? texture(t_diffuse_texture, v_uv0) : vec4(u_clay, 1.0);
    vec3 albedo = tex.rgb;
    float damage = 0.0;
    if (has_damage_mask_1) damage += dot(texture(t_damage_mask_1, v_uv0), vec4(m_damage_state_0, m_damage_state_1, m_damage_state_2, m_damage_state_3));
    if (has_damage_mask_2) damage += dot(texture(t_damage_mask_2, v_uv0), vec4(m_damage_state_4, m_damage_state_5, m_damage_state_6, m_damage_state_7));
    damage = clamp(damage, 0.0, 1.0);
    if (has_x94a590de74b1f5c1) albedo = mix(albedo, texture(t_x94a590de74b1f5c1, v_uv0).rgb, damage);
    if (m_hue_shift_enable || m_saturation_shift_enable) { vec3 h = toHsv(albedo); if (m_hue_shift_enable) h.x = fract(h.x + m_hue_shift); if (m_saturation_shift_enable) h.y = clamp(h.y + m_saturation_shift, 0., 1.); albedo = toRgb(h); }
    if (m_tone_shift_enable) albedo = mix(albedo, dot(albedo, vec3(.2126, .7152, .0722)) * m_tone_shift_tint_color, clamp(m_tone_shift, 0., 1.));
    albedo *= m_diffuse_color;

    // --- hand-inked detail layer
    float ink = 0.0;
    if (has_detail_texture) {
        float d = texture(t_detail_texture, u_detail_uv == 1 ? v_uv1 : u_detail_uv == 2 ? v_uv2 : u_detail_uv == 3 ? v_uv3 : v_uv0).r;
        // bright = ink
        if (u_detail_sdf) { float w = max(fwidth(d), 0.02); ink = smoothstep(0.5 - w, 0.5 + w, d); } else ink = smoothstep(0.1, 0.6, d);   // keeps thin lines solid from a distance
        ink = clamp(ink * u_detail_strength, 0., 1.);
    }

    // --- normal
    vec3 Ng = normalize(v_normal); if (u_two_sided && !gl_FrontFacing) Ng = -Ng;
    vec3 N = Ng;
    if (m_enable_normal_maps && has_normal_map_texture && dot(v_tangent.xyz, v_tangent.xyz) > 0.01) {
        vec3 T = normalize(v_tangent.xyz - Ng * dot(Ng, v_tangent.xyz)); vec3 B = cross(Ng, T) * (v_tangent.w < 0. ? -1. : 1.);
        vec3 n = unpackNormal(texture(t_normal_map_texture, v_uv0));
        if (has_x3f380050afd9f81f && damage > 0.) n = normalize(mix(n, unpackNormal(texture(t_x3f380050afd9f81f, v_uv0)), damage));
        N = normalize(T * n.x + B * n.y + Ng * n.z);
    }

    // --- specular
    vec4 sp = (m_use_specular_map && has_specular_map_texture) ? texture(t_specular_map_texture, v_uv0) : vec4(vec3(0.037), 0.17);
    vec3 F0 = sp.rgb * m_specular_color; float gloss = clamp((m_use_gloss_map ? sp.a : 0.17) * m_gloss_intensity, 0., 1.);
    float power = exp2(1. + 9. * gloss), ao = 1.0;
    if (m_use_ambient_occlusion && has_x62c4957578189f07) ao = mix(1.0, texture(t_x62c4957578189f07, v_uv0).r, clamp(m_ambient_occlusion_intensity, 0., 1.));

    // --- light
    vec3 V = normalize(u_eye - v_pos), L = normalize(u_key_dir), H = normalize(L + V);
    float nl = band(clamp(dot(N, L), 0., 1.)), nv = clamp(dot(N, V), 0., 1.);
    if (u_gb && u_gb_shadow) nl *= shadow(Ng, L);
    vec3 rim = u_rim_color * pow(1. - nv, 3.) * clamp(.5 + .5 * dot(N, -L), 0., 1.) * 4.;
    vec3 F = F0 + (1. - F0) * pow(1. - clamp(dot(H, V), 0., 1.), 5.);
    vec3 c = albedo * mix(u_ground, u_sky, N.y * .5 + .5) * ao;
    c += (albedo + F * (power + 8.) / 25. * pow(clamp(dot(N, H), 0., 1.), power)) * u_key_color * nl;
    c += (F0 + 0.08) * rim;
    if (u_gb) {                                                 // --- Graphic Black
        float light = dot(u_key_color * nl * .45 + rim * .25, vec3(.2126, .7152, .0722)), w = max(u_gb_softness, .002);
        float black = (1. - smoothstep(u_gb_threshold - w, u_gb_threshold + w, light)) * u_gb_alpha;
        black *= 1. - smoothstep(u_gb_near, max(u_gb_far, u_gb_near + .001), distance(u_eye, v_pos));
        c = mix(c, vec3(0.), black);
    }
    if (m_use_emissive_texture && has_emissive_texture) c += texture(t_emissive_texture, v_uv0).rgb * m_emissive_tint * m_emissive_intensity;

    c = mix(c, m_detail_color, ink);                            // on top of the light, so the lines stay pure black

    float alpha = u_blend ? tex.a : 1.0;
    if (u_alpha_test && tex.a < 0.5) discard;
    c *= u_exposure; c = c / (1. + max(max(c.r, c.g), c.b) * 0.25);
    bool raw = u_view != 0;                                     // inspection views
    if (u_view == 1) { c = mix(albedo, m_detail_color, ink); raw = false; }
    else if (u_view == 2) c = Ng * .5 + .5;
    else if (u_view == 3) c = N * .5 + .5;
    else if (u_view == 4) c = v_tangent.xyz * .5 + .5;
    else if (u_no_data) c = vec3(.16) + .16 * nv;
    else if (u_view == 5 || u_view == 6 || u_view == 13 || u_view == 14) { vec2 uv = u_view == 5 ? v_uv0 : u_view == 6 ? v_uv1 : u_view == 13 ? v_uv2 : v_uv3; vec2 g = floor(uv * 16.); float k = mod(g.x + g.y, 2.); c = mix(vec3(fract(uv), .25), vec3(1.), .25 + .25 * k); }
    else if (u_view == 7) c = vec3(v_color1.a);
    else if (u_view == 15) c = v_color0.rgb;
    else if (u_view == 16) c = v_color1.rgb;
    else if (u_view == 17) c = vec3(v_color0.a);
    else if (u_view == 8) c = pow(sp.rgb, vec3(1. / 2.2));
    else if (u_view == 9) c = vec3(gloss);
    else if (u_view == 10) c = u_clay;
    else if (u_view == 11) c = mix(vec3(.08, .10, .22), mix(vec3(.1, .7, .6), vec3(1., .45, .1), v_weight), smoothstep(0., .25, v_weight)) * (.6 + .4 * nl);
    else if (u_view == 12) c = vec3(1. - ink);
    if (!raw) c = pow(max(c, 0.), vec3(1. / 2.2));
    o_color = vec4(mix(c, vec3(1., .55, .2), u_highlight), alpha);
}
)GLSL";
const char* SRC_LINE_VERT = R"GLSL(#version 330 core
// Ink outline: the mesh is pushed outwards along its normals and only its back faces are drawn.
in vec3 a_pos; in vec3 a_normal;
uniform mat4 u_viewproj, u_model; uniform vec3 u_eye; uniform float u_line_scale;
uniform float m_maximum_line_width = 1.0;
void main() { vec3 p = (u_model * vec4(a_pos, 1.0)).xyz; float d = distance(u_eye, p); gl_Position = u_viewproj * vec4(p + normalize(mat3(u_model) * a_normal) * m_maximum_line_width * u_line_scale * d * 0.0011, 1.0); }
)GLSL";
const char* SRC_LINE_FRAG = R"GLSL(#version 330 core
uniform vec3 m_line_color = vec3(0.0);
out vec4 o_color;
void main() { o_color = vec4(pow(max(m_line_color, 0.0), vec3(1.0 / 2.2)), 1.0); }
)GLSL";
const char* SRC_FLAT_FRAG = R"GLSL(#version 330 core
uniform vec4 u_flat; out vec4 o_color; void main() { o_color = u_flat; }
)GLSL";
