// Writing textures: .d3dtx, .dds, .png and .tga.
#pragma once
#include "core.h"
struct Image { int w = 0, h = 0; Bytes px; }; // RGBA8
bool canEncode(u32 fmt); bool hasAlphaChannel(u32 fmt); u32 fullMips(u32 w, u32 h, u32 fmt);
size_t mipBytes(u32 w, u32 h, u32 fmt, u32* pitch = nullptr); // one level as the game stores it
Image resize(const Image& a, int w, int h, bool srgb);
struct EncodeJob { Image img; u32 fmt = 64, mips = 1; bool srgb = true, normal = false; const Texture* raw = nullptr; }; // raw: a DDS in the same format whose levels are copied as they are
std::vector<Bytes> encodeMips(const EncodeJob& j);
void toStored(Image& im, const Texture& t, u32 fmt);  // from the order people edit in to the order the game stores
void toNatural(Image& im, const Texture& t);          // and back
// A texture with new pixels. Everything else in the original file is kept.
Bytes buildD3dtx(const Texture& orig, const std::string& name, u32 w, u32 h, u32 fmt, const std::vector<Bytes>& mips);
Bytes ddsWrite(const Texture& t);
