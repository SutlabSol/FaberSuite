#include "stb_truetype.h"

#include "fs_rml_font_stb.h"

#include <RmlUi/Core/RenderManager.h>
#include <RmlUi/Core/StringUtilities.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

static std::string ToLowerStr(const std::string& s)
{
	std::string out = s;
	for (char& ch : out)
		ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
	return out;
}

static uint32_t DecodeUtf8(const char*& p, const char* end)
{
	unsigned char c = static_cast<unsigned char>(*p++);
	if (c < 0x80)
		return c;
	if ((c & 0xE0) == 0xC0 && p < end)
	{
		unsigned char c1 = static_cast<unsigned char>(*p++);
		return ((c & 0x1FU) << 6) | (c1 & 0x3FU);
	}
	if ((c & 0xF0) == 0xE0 && (p + 1) < end)
	{
		unsigned char c1 = static_cast<unsigned char>(*p++);
		unsigned char c2 = static_cast<unsigned char>(*p++);
		return ((c & 0x0FU) << 12) | ((c1 & 0x3FU) << 6) | (c2 & 0x3FU);
	}
	if ((c & 0xF8) == 0xF0 && (p + 2) < end)
	{
		unsigned char c1 = static_cast<unsigned char>(*p++);
		unsigned char c2 = static_cast<unsigned char>(*p++);
		unsigned char c3 = static_cast<unsigned char>(*p++);
		return ((c & 0x07U) << 18) | ((c1 & 0x3FU) << 12) | ((c2 & 0x3FU) << 6) | (c3 & 0x3FU);
	}
	return '?';
}

FsRmlFontStb::FsRmlFontStb() = default;

FsRmlFontStb::~FsRmlFontStb()
{
	ReleaseFontResources();
}

void FsRmlFontStb::Initialize() {}

void FsRmlFontStb::Shutdown()
{
	ReleaseFontResources();
	blobs.clear();
}

void FsRmlFontStb::ReleaseFontResources()
{
	for (SizedFace* f : faces)
	{
		if (f->stb_info)
		{
			delete static_cast<stbtt_fontinfo*>(f->stb_info);
			f->stb_info = nullptr;
		}
		f->callback_tex.Release();
		delete f;
	}
	faces.clear();
	face_cache.clear();
}

bool FsRmlFontStb::LoadFontFaceAliased(const Rml::String& file_name, const Rml::String& family,
	Rml::Style::FontWeight weight, bool fallback_face)
{
	FILE* fp = std::fopen(file_name.c_str(), "rb");
	if (!fp)
		return false;
	std::fseek(fp, 0, SEEK_END);
	long len = std::ftell(fp);
	std::fseek(fp, 0, SEEK_SET);
	if (len <= 0 || len > 32 * 1024 * 1024)
	{
		std::fclose(fp);
		return false;
	}
	FontBlob blob;
	blob.family_lower = ToLowerStr(family);
	blob.weight = weight;
	blob.fallback = fallback_face;
	blob.ttf_bytes.resize(static_cast<size_t>(len));
	size_t rd = std::fread(blob.ttf_bytes.data(), 1, static_cast<size_t>(len), fp);
	std::fclose(fp);
	if (rd != static_cast<size_t>(len))
		return false;

	stbtt_fontinfo test_info;
	if (!stbtt_InitFont(&test_info, blob.ttf_bytes.data(), stbtt_GetFontOffsetForIndex(blob.ttf_bytes.data(), 0)))
		return false;

	blobs.push_back(std::move(blob));
	return true;
}

bool FsRmlFontStb::LoadFontFace(const Rml::String& file_name, int face_index, bool fallback_face, Rml::Style::FontWeight weight)
{
	(void)face_index;
	size_t slash = file_name.find_last_of("\\/");
	std::string stem = (slash == std::string::npos) ? file_name : file_name.substr(slash + 1);
	size_t dot = stem.rfind('.');
	if (dot != std::string::npos)
		stem = stem.substr(0, dot);
	return LoadFontFaceAliased(file_name, stem, weight, fallback_face);
}

bool FsRmlFontStb::LoadFontFace(Rml::Span<const Rml::byte> data, int face_index, const Rml::String& family,
	Rml::Style::FontStyle style, Rml::Style::FontWeight weight, bool fallback_face)
{
	(void)style;
	if (data.empty())
		return false;
	FontBlob blob;
	blob.family_lower = ToLowerStr(family);
	blob.weight = weight;
	blob.fallback = fallback_face;
	blob.ttf_bytes.assign(data.begin(), data.end());
	stbtt_fontinfo test_info;
	if (!stbtt_InitFont(&test_info, blob.ttf_bytes.data(), stbtt_GetFontOffsetForIndex(blob.ttf_bytes.data(), face_index)))
		return false;
	blobs.push_back(std::move(blob));
	return true;
}

Rml::FontFaceHandle FsRmlFontStb::GetFontFaceHandle(const Rml::String& family, Rml::Style::FontStyle style,
	Rml::Style::FontWeight weight, int size)
{
	(void)style;
	if (blobs.empty())
		return 0;
	if (size < 8) size = 8;
	if (size > 128) size = 128;

	std::string fam = ToLowerStr(family);
	bool want_bold = (static_cast<int>(weight) >= 600);
	std::string key = fam + "|" + (want_bold ? "b" : "n") + "|" + std::to_string(size);
	auto it = face_cache.find(key);
	if (it != face_cache.end())
		return it->second;

	int best_idx = 0;
	int best_score = -1;
	for (size_t i = 0; i < blobs.size(); i++)
	{
		const FontBlob& b = blobs[i];
		bool is_bold = (static_cast<int>(b.weight) >= 600);
		int score = 0;
		if (b.family_lower == fam) score += 20;
		else if (fam.find("sans") != std::string::npos && b.family_lower.find("ui") != std::string::npos) score += 10;
		else if (b.fallback) score += 5;
		if (is_bold == want_bold) score += 8;
		if (score > best_score)
		{
			best_score = score;
			best_idx = static_cast<int>(i);
		}
	}

	SizedFace* face = new SizedFace();
	face->blob_index = best_idx;
	face->size_px = size;
	stbtt_fontinfo* info = new stbtt_fontinfo();
	const unsigned char* bytes = blobs[best_idx].ttf_bytes.data();
	if (!stbtt_InitFont(info, bytes, stbtt_GetFontOffsetForIndex(bytes, 0)))
	{
		delete info;
		delete face;
		return 0;
	}
	face->stb_info = info;
	face->scale = stbtt_ScaleForMappingEmToPixels(info, static_cast<float>(size));

	int asc = 0, desc = 0, gap = 0;
	stbtt_GetFontVMetrics(info, &asc, &desc, &gap);
	face->metrics.size = size;
	face->metrics.ascent = std::ceil(asc * face->scale);
	face->metrics.descent = std::ceil(-desc * face->scale);
	face->metrics.line_spacing = std::ceil((asc - desc + gap) * face->scale);
	face->metrics.x_height = face->metrics.ascent * 0.58f;
	face->metrics.underline_position = std::max(1.0f, face->metrics.descent * 0.4f);
	face->metrics.underline_thickness = std::max(1.0f, static_cast<float>(size) / 14.0f);

	/* Pack ASCII + common UI punctuation into an anti-aliased RGBA premultiplied atlas */
	std::vector<uint32_t> cps;
	for (uint32_t c = 32; c <= 126; c++)
		cps.push_back(c);
	static const uint32_t k_extra[] = { 0x00B7, 0x00D7, 0x2013, 0x2014, 0x2022, 0x2026, 0x2192, 0x25B6 };
	for (uint32_t c : k_extra)
		cps.push_back(c);

	int aw = (size >= 28) ? 1024 : 512;
	int ah = (size >= 28) ? 1024 : 512;
	face->atlas_w = aw;
	face->atlas_h = ah;
	face->atlas_rgba.assign(static_cast<size_t>(aw) * ah * 4, 0);

	int pen_x = 2;
	int pen_y = 2;
	int row_h = 0;
	for (uint32_t cp : cps)
	{
		int gi = stbtt_FindGlyphIndex(info, static_cast<int>(cp));
		int adv = 0, lsb = 0;
		stbtt_GetCodepointHMetrics(info, static_cast<int>(cp), &adv, &lsb);
		GlyphInfo g;
		g.valid = true;
		g.glyph_index = gi;
		g.advance = adv * face->scale;

		int bw = 0, bh = 0, xoff = 0, yoff = 0;
		unsigned char* bmp = stbtt_GetCodepointBitmap(info, 0, face->scale, static_cast<int>(cp), &bw, &bh, &xoff, &yoff);
		if (bmp && bw > 0 && bh > 0)
		{
			if (pen_x + bw + 2 >= aw)
			{
				pen_x = 2;
				pen_y += row_h + 2;
				row_h = 0;
			}
			if (pen_y + bh + 2 < ah)
			{
				for (int ry = 0; ry < bh; ry++)
				{
					unsigned char* dst = face->atlas_rgba.data() + ((static_cast<size_t>(pen_y + ry) * aw) + pen_x) * 4;
					const unsigned char* src = bmp + static_cast<size_t>(ry) * bw;
					for (int rx = 0; rx < bw; rx++)
					{
						unsigned char a = src[rx];
						dst[rx * 4 + 0] = a;
						dst[rx * 4 + 1] = a;
						dst[rx * 4 + 2] = a;
						dst[rx * 4 + 3] = a;
					}
				}
				g.x0 = static_cast<float>(xoff);
				g.y0 = static_cast<float>(yoff);
				g.x1 = static_cast<float>(xoff + bw);
				g.y1 = static_cast<float>(yoff + bh);
				g.u0 = static_cast<float>(pen_x) / static_cast<float>(aw);
				g.v0 = static_cast<float>(pen_y) / static_cast<float>(ah);
				g.u1 = static_cast<float>(pen_x + bw) / static_cast<float>(aw);
				g.v1 = static_cast<float>(pen_y + bh) / static_cast<float>(ah);
				pen_x += bw + 2;
				if (bh > row_h) row_h = bh;
			}
			stbtt_FreeBitmap(bmp, nullptr);
		}
		face->glyphs[cp] = g;
	}

	faces.push_back(face);
	Rml::FontFaceHandle handle = reinterpret_cast<Rml::FontFaceHandle>(face);
	face_cache[key] = handle;
	return handle;
}

Rml::FontEffectsHandle FsRmlFontStb::PrepareFontEffects(Rml::FontFaceHandle handle, const Rml::FontEffectList& font_effects)
{
	(void)handle;
	(void)font_effects;
	return 0;
}

const Rml::FontMetrics& FsRmlFontStb::GetFontMetrics(Rml::FontFaceHandle handle)
{
	static const Rml::FontMetrics k_empty = {};
	SizedFace* face = reinterpret_cast<SizedFace*>(handle);
	return face ? face->metrics : k_empty;
}

const FsRmlFontStb::GlyphInfo* FsRmlFontStb::FindGlyph(SizedFace* face, uint32_t codepoint)
{
	auto it = face->glyphs.find(codepoint);
	if (it != face->glyphs.end())
		return &it->second;
	it = face->glyphs.find('?');
	return (it != face->glyphs.end()) ? &it->second : nullptr;
}

int FsRmlFontStb::GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView string,
	const Rml::TextShapingContext& text_shaping_context, Rml::Character prior_character)
{
	SizedFace* face = reinterpret_cast<SizedFace*>(handle);
	if (!face || string.empty())
		return 0;
	stbtt_fontinfo* info = static_cast<stbtt_fontinfo*>(face->stb_info);
	float width = 0.0f;
	uint32_t prev = static_cast<uint32_t>(prior_character);
	const char* p = string.begin();
	const char* end = string.end();
	while (p < end)
	{
		uint32_t cp = DecodeUtf8(p, end);
		const GlyphInfo* g = FindGlyph(face, cp);
		if (!g)
			continue;
		if (prev != 0 && info)
			width += stbtt_GetCodepointKernAdvance(info, static_cast<int>(prev), static_cast<int>(cp)) * face->scale;
		width += g->advance + text_shaping_context.letter_spacing;
		prev = cp;
	}
	return static_cast<int>(std::ceil(width));
}

bool FsRmlFontStb::EnsureAtlasBuilt(SizedFace* face, Rml::RenderManager& render_manager)
{
	if (face->callback_tex && face->tex_owner == &render_manager)
		return true;
	int aw = face->atlas_w;
	int ah = face->atlas_h;
	const std::vector<unsigned char>* rgba = &face->atlas_rgba;
	face->callback_tex = render_manager.MakeCallbackTexture(
		[aw, ah, rgba](const Rml::CallbackTextureInterface& ti) -> bool {
			return ti.GenerateTexture({rgba->data(), rgba->size()}, {aw, ah});
		});
	face->tex_owner = &render_manager;
	return static_cast<bool>(face->callback_tex);
}

int FsRmlFontStb::GenerateString(Rml::RenderManager& render_manager, Rml::FontFaceHandle face_handle,
	Rml::FontEffectsHandle font_effects_handle, Rml::StringView string,
	Rml::Vector2f position, Rml::ColourbPremultiplied colour, float opacity,
	const Rml::TextShapingContext& text_shaping_context, Rml::TexturedMeshList& mesh_list)
{
	(void)font_effects_handle;
	SizedFace* face = reinterpret_cast<SizedFace*>(face_handle);
	if (!face || string.empty())
		return 0;
	if (!EnsureAtlasBuilt(face, render_manager))
		return 0;

	Rml::ColourbPremultiplied c = colour;
	if (opacity < 1.0f)
	{
		float a = std::max(0.0f, std::min(1.0f, opacity));
		c.red = static_cast<unsigned char>(c.red * a);
		c.green = static_cast<unsigned char>(c.green * a);
		c.blue = static_cast<unsigned char>(c.blue * a);
		c.alpha = static_cast<unsigned char>(c.alpha * a);
	}

	Rml::TexturedMesh tm;
	tm.texture = face->callback_tex;

	stbtt_fontinfo* info = static_cast<stbtt_fontinfo*>(face->stb_info);
	float pen_x = position.x;
	float baseline_y = position.y;
	uint32_t prev = 0;
	const char* p = string.begin();
	const char* end = string.end();

	while (p < end)
	{
		uint32_t cp = DecodeUtf8(p, end);
		const GlyphInfo* g = FindGlyph(face, cp);
		if (!g)
			continue;
		if (prev != 0 && info)
			pen_x += stbtt_GetCodepointKernAdvance(info, static_cast<int>(prev), static_cast<int>(cp)) * face->scale;

		if (g->x1 > g->x0 && g->y1 > g->y0)
		{
			float qx0 = std::floor(pen_x + g->x0 + 0.5f);
			float qy0 = std::floor(baseline_y + g->y0 + 0.5f);
			float qx1 = qx0 + (g->x1 - g->x0);
			float qy1 = qy0 + (g->y1 - g->y0);

			int base = static_cast<int>(tm.mesh.vertices.size());
			tm.mesh.vertices.push_back({{qx0, qy0}, c, {g->u0, g->v0}});
			tm.mesh.vertices.push_back({{qx1, qy0}, c, {g->u1, g->v0}});
			tm.mesh.vertices.push_back({{qx1, qy1}, c, {g->u1, g->v1}});
			tm.mesh.vertices.push_back({{qx0, qy1}, c, {g->u0, g->v1}});
			tm.mesh.indices.push_back(base + 0);
			tm.mesh.indices.push_back(base + 1);
			tm.mesh.indices.push_back(base + 2);
			tm.mesh.indices.push_back(base + 0);
			tm.mesh.indices.push_back(base + 2);
			tm.mesh.indices.push_back(base + 3);
		}
		pen_x += g->advance + text_shaping_context.letter_spacing;
		prev = cp;
	}

	if (!tm.mesh.indices.empty())
		mesh_list.push_back(std::move(tm));

	return static_cast<int>(std::ceil(pen_x - position.x));
}

int FsRmlFontStb::GetVersion(Rml::FontFaceHandle handle)
{
	SizedFace* face = reinterpret_cast<SizedFace*>(handle);
	return face ? face->version : 1;
}
