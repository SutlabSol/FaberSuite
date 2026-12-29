#ifndef FS_RML_RENDER_SDL3_H
#define FS_RML_RENDER_SDL3_H

#include <RmlUi/Core/RenderInterface.h>
#include <SDL3/SDL.h>
#include <vector>

class FsRmlRenderSDL3 : public Rml::RenderInterface {
public:
	explicit FsRmlRenderSDL3(SDL_Renderer* renderer);
	~FsRmlRenderSDL3() override;

	void BeginFrame(bool clear_bg = false);
	void EndFrame();

	Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) override;
	void ReleaseGeometry(Rml::CompiledGeometryHandle geometry) override;
	void RenderGeometry(Rml::CompiledGeometryHandle handle, Rml::Vector2f translation, Rml::TextureHandle texture) override;

	Rml::TextureHandle LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String& source) override;
	Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i source_dimensions) override;
	void ReleaseTexture(Rml::TextureHandle texture_handle) override;

	void EnableScissorRegion(bool enable) override;
	void SetScissorRegion(Rml::Rectanglei region) override;

	void SetTransform(const Rml::Matrix4f* transform) override;

private:
	struct GeometryData {
		std::vector<Rml::Vertex> vertices;
		std::vector<int> indices;
	};

	SDL_Renderer* renderer = nullptr;
	SDL_BlendMode premul_blend = SDL_BLENDMODE_BLEND;
	SDL_Rect scissor_rect = {0, 0, 0, 0};
	bool scissor_enabled = false;
	bool has_transform = false;
	Rml::Matrix4f current_transform = Rml::Matrix4f::Identity();
	std::vector<SDL_Vertex> scratch_verts;
	void* wic_factory = nullptr;
	bool com_inited = false;
};

#endif
