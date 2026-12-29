#include "fs_rml_render_sdl3.h"

#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/Core.h>
#include <cstring>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wincodec.h>
#include <shlwapi.h>
#endif

FsRmlRenderSDL3::FsRmlRenderSDL3(SDL_Renderer* renderer) : renderer(renderer)
{
	premul_blend = SDL_ComposeCustomBlendMode(
		SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
		SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
#ifdef _WIN32
	HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	com_inited = (hr == S_OK || hr == S_FALSE);
	IWICImagingFactory* factory = nullptr;
	if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
		wic_factory = factory;
#endif
}

FsRmlRenderSDL3::~FsRmlRenderSDL3()
{
#ifdef _WIN32
	if (wic_factory)
	{
		static_cast<IWICImagingFactory*>(wic_factory)->Release();
		wic_factory = nullptr;
	}
	if (com_inited)
	{
		CoUninitialize();
		com_inited = false;
	}
#endif
}

void FsRmlRenderSDL3::BeginFrame(bool clear_bg)
{
	SDL_SetRenderViewport(renderer, nullptr);
	SDL_SetRenderClipRect(renderer, nullptr);
	scissor_enabled = false;
	has_transform = false;
	if (clear_bg)
	{
		SDL_SetRenderDrawColor(renderer, 12, 16, 22, 255);
		SDL_RenderClear(renderer);
	}
	SDL_SetRenderDrawBlendMode(renderer, premul_blend);
}

void FsRmlRenderSDL3::EndFrame()
{
	SDL_SetRenderClipRect(renderer, nullptr);
	scissor_enabled = false;
}

Rml::CompiledGeometryHandle FsRmlRenderSDL3::CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices)
{
	GeometryData* data = new GeometryData();
	data->vertices.assign(vertices.begin(), vertices.end());
	data->indices.assign(indices.begin(), indices.end());
	return reinterpret_cast<Rml::CompiledGeometryHandle>(data);
}

void FsRmlRenderSDL3::ReleaseGeometry(Rml::CompiledGeometryHandle geometry)
{
	delete reinterpret_cast<GeometryData*>(geometry);
}

void FsRmlRenderSDL3::SetTransform(const Rml::Matrix4f* transform)
{
	if (transform)
	{
		has_transform = true;
		current_transform = *transform;
	}
	else
	{
		has_transform = false;
		current_transform = Rml::Matrix4f::Identity();
	}
}

void FsRmlRenderSDL3::RenderGeometry(Rml::CompiledGeometryHandle handle, Rml::Vector2f translation, Rml::TextureHandle texture)
{
	if (!handle || !renderer)
		return;
	const GeometryData* geom = reinterpret_cast<const GeometryData*>(handle);
	const size_t nverts = geom->vertices.size();
	const size_t nidx = geom->indices.size();
	if (nverts == 0 || nidx == 0)
		return;

	scratch_verts.resize(nverts);
	for (size_t i = 0; i < nverts; i++)
	{
		const Rml::Vertex& v = geom->vertices[i];
		float px = v.position.x + translation.x;
		float py = v.position.y + translation.y;
		if (has_transform)
		{
			Rml::Vector4f tp = current_transform * Rml::Vector4f(px, py, 0.0f, 1.0f);
			if (tp.w != 0.0f && tp.w != 1.0f)
			{
				px = tp.x / tp.w;
				py = tp.y / tp.w;
			}
			else
			{
				px = tp.x;
				py = tp.y;
			}
		}
		scratch_verts[i].position.x = px;
		scratch_verts[i].position.y = py;
		scratch_verts[i].tex_coord.x = v.tex_coord.x;
		scratch_verts[i].tex_coord.y = v.tex_coord.y;
		scratch_verts[i].color.r = v.colour.red / 255.0f;
		scratch_verts[i].color.g = v.colour.green / 255.0f;
		scratch_verts[i].color.b = v.colour.blue / 255.0f;
		scratch_verts[i].color.a = v.colour.alpha / 255.0f;
	}

	SDL_Texture* tex = reinterpret_cast<SDL_Texture*>(texture);
	SDL_RenderGeometry(renderer, tex, scratch_verts.data(), static_cast<int>(nverts),
		geom->indices.data(), static_cast<int>(nidx));
}

static void PremultiplyRGBA(unsigned char* px, size_t pixel_count)
{
	for (size_t i = 0; i < pixel_count; i++)
	{
		unsigned int a = px[i * 4 + 3];
		if (a == 255)
			continue;
		if (a == 0)
		{
			px[i * 4 + 0] = 0;
			px[i * 4 + 1] = 0;
			px[i * 4 + 2] = 0;
		}
		else
		{
			px[i * 4 + 0] = static_cast<unsigned char>((static_cast<unsigned int>(px[i * 4 + 0]) * a + 127U) / 255U);
			px[i * 4 + 1] = static_cast<unsigned char>((static_cast<unsigned int>(px[i * 4 + 1]) * a + 127U) / 255U);
			px[i * 4 + 2] = static_cast<unsigned char>((static_cast<unsigned int>(px[i * 4 + 2]) * a + 127U) / 255U);
		}
	}
}

#ifdef _WIN32
static bool DecodeImageWIC(IWICImagingFactory* factory, const unsigned char* data, size_t size, int& out_w, int& out_h, std::vector<unsigned char>& out_rgba)
{
	if (!factory || !data || size == 0)
		return false;

	IWICStream* stream = nullptr;
	IWICBitmapDecoder* decoder = nullptr;
	IWICBitmapFrameDecode* frame = nullptr;
	IWICFormatConverter* converter = nullptr;
	bool ok = false;

	if (SUCCEEDED(factory->CreateStream(&stream)) &&
		SUCCEEDED(stream->InitializeFromMemory(const_cast<BYTE*>(data), static_cast<DWORD>(size))) &&
		SUCCEEDED(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) &&
		SUCCEEDED(decoder->GetFrame(0, &frame)) &&
		SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
		SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
	{
		UINT w = 0, h = 0;
		if (SUCCEEDED(converter->GetSize(&w, &h)) && w > 0 && h > 0 && w <= 8192 && h <= 8192)
		{
			UINT stride = w * 4;
			out_rgba.resize(static_cast<size_t>(stride) * h);
			if (SUCCEEDED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(out_rgba.size()), out_rgba.data())))
			{
				PremultiplyRGBA(out_rgba.data(), static_cast<size_t>(w) * h);
				out_w = static_cast<int>(w);
				out_h = static_cast<int>(h);
				ok = true;
			}
		}
	}

	if (converter) converter->Release();
	if (frame) frame->Release();
	if (decoder) decoder->Release();
	if (stream) stream->Release();
	return ok;
}
#endif

Rml::TextureHandle FsRmlRenderSDL3::LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String& source)
{
	Rml::FileInterface* fi = Rml::GetFileInterface();
	if (!fi)
		return 0;
	Rml::FileHandle fh = fi->Open(source);
	if (!fh)
		return 0;

	fi->Seek(fh, 0, SEEK_END);
	size_t file_size = fi->Tell(fh);
	fi->Seek(fh, 0, SEEK_SET);
	if (file_size == 0 || file_size > 32 * 1024 * 1024)
	{
		fi->Close(fh);
		return 0;
	}

	std::vector<unsigned char> raw(file_size);
	fi->Read(raw.data(), file_size, fh);
	fi->Close(fh);

	int w = 0, h = 0;
	std::vector<unsigned char> rgba;
#ifdef _WIN32
	if (!DecodeImageWIC(static_cast<IWICImagingFactory*>(wic_factory), raw.data(), raw.size(), w, h, rgba))
		return 0;
#else
	return 0;
#endif

	texture_dimensions = {w, h};
	return GenerateTexture({rgba.data(), rgba.size()}, texture_dimensions);
}

Rml::TextureHandle FsRmlRenderSDL3::GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i source_dimensions)
{
	if (!renderer || source_dimensions.x <= 0 || source_dimensions.y <= 0)
		return 0;
	SDL_Texture* tex = SDL_CreateTexture(
		renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
		source_dimensions.x, source_dimensions.y);
	if (!tex)
		return 0;
	SDL_UpdateTexture(tex, nullptr, source.data(), source_dimensions.x * 4);
	SDL_SetTextureBlendMode(tex, premul_blend);
	SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	return reinterpret_cast<Rml::TextureHandle>(tex);
}

void FsRmlRenderSDL3::ReleaseTexture(Rml::TextureHandle texture_handle)
{
	if (texture_handle)
		SDL_DestroyTexture(reinterpret_cast<SDL_Texture*>(texture_handle));
}

void FsRmlRenderSDL3::EnableScissorRegion(bool enable)
{
	scissor_enabled = enable;
	if (enable)
		SDL_SetRenderClipRect(renderer, &scissor_rect);
	else
		SDL_SetRenderClipRect(renderer, nullptr);
}

void FsRmlRenderSDL3::SetScissorRegion(Rml::Rectanglei region)
{
	scissor_rect.x = region.Left();
	scissor_rect.y = region.Top();
	scissor_rect.w = region.Width();
	scissor_rect.h = region.Height();
	if (scissor_enabled)
		SDL_SetRenderClipRect(renderer, &scissor_rect);
}
