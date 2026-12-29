#ifndef FS_RML_FONT_STB_H
#define FS_RML_FONT_STB_H

#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Core/CallbackTexture.h>
#include <string>
#include <unordered_map>
#include <vector>

class FsRmlFontStb : public Rml::FontEngineInterface {
public:
	FsRmlFontStb();
	~FsRmlFontStb() override;

	void Initialize() override;
	void Shutdown() override;

	bool LoadFontFace(const Rml::String& file_name, int face_index, bool fallback_face, Rml::Style::FontWeight weight) override;
	bool LoadFontFace(Rml::Span<const Rml::byte> data, int face_index, const Rml::String& family,
		Rml::Style::FontStyle style, Rml::Style::FontWeight weight, bool fallback_face) override;

	Rml::FontFaceHandle GetFontFaceHandle(const Rml::String& family, Rml::Style::FontStyle style,
		Rml::Style::FontWeight weight, int size) override;

	Rml::FontEffectsHandle PrepareFontEffects(Rml::FontFaceHandle handle, const Rml::FontEffectList& font_effects) override;
	const Rml::FontMetrics& GetFontMetrics(Rml::FontFaceHandle handle) override;

	int GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView string,
		const Rml::TextShapingContext& text_shaping_context,
		Rml::Character prior_character = Rml::Character::Null) override;

	int GenerateString(Rml::RenderManager& render_manager, Rml::FontFaceHandle face_handle,
		Rml::FontEffectsHandle font_effects_handle, Rml::StringView string,
		Rml::Vector2f position, Rml::ColourbPremultiplied colour, float opacity,
		const Rml::TextShapingContext& text_shaping_context, Rml::TexturedMeshList& mesh_list) override;

	int GetVersion(Rml::FontFaceHandle handle) override;
	void ReleaseFontResources() override;

	bool LoadFontFaceAliased(const Rml::String& file_name, const Rml::String& family,
		Rml::Style::FontWeight weight, bool fallback_face = false);

private:
	struct FontBlob {
		std::string family_lower;
		Rml::Style::FontWeight weight = Rml::Style::FontWeight::Normal;
		bool fallback = false;
		std::vector<unsigned char> ttf_bytes;
	};

	struct GlyphInfo {
		bool valid = false;
		float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
		float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
		float advance = 0;
		int glyph_index = 0;
	};

	struct SizedFace {
		int blob_index = -1;
		int size_px = 16;
		float scale = 1.0f;
		Rml::FontMetrics metrics = {};
		int atlas_w = 512;
		int atlas_h = 512;
		std::vector<unsigned char> atlas_rgba;
		Rml::CallbackTexture callback_tex;
		Rml::RenderManager* tex_owner = nullptr;
		std::unordered_map<uint32_t, GlyphInfo> glyphs;
		int version = 1;
		void* stb_info = nullptr; // stbtt_fontinfo*
	};

	bool EnsureAtlasBuilt(SizedFace* face, Rml::RenderManager& render_manager);
	const GlyphInfo* FindGlyph(SizedFace* face, uint32_t codepoint);

	std::vector<FontBlob> blobs;
	std::vector<SizedFace*> faces;
	std::unordered_map<std::string, Rml::FontFaceHandle> face_cache;
};

#endif
