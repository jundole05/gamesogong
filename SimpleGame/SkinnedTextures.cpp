#include "SkinnedTextures.h"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <map>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace skeletal
{
    namespace
    {
        using Microsoft::WRL::ComPtr;

        struct SharedImage
        {
            GLuint id = 0;
            unsigned references = 0;
            std::uint64_t bytes = 0;
        };

        using ImageKey = std::pair<bool, std::vector<unsigned char>>;
        std::map<ImageKey, SharedImage> sharedImages;

        bool Decode(IWICImagingFactory* factory,
                    const EmbeddedImage& image,
                    UINT& width,
                    UINT& height,
                    std::vector<unsigned char>& pixels)
        {
            ComPtr<IWICStream> stream;
            ComPtr<IWICBitmapDecoder> decoder;
            ComPtr<IWICBitmapFrameDecode> frame;
            ComPtr<IWICFormatConverter> converter;
            if (FAILED(factory->CreateStream(stream.GetAddressOf())) ||
                FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(image.png.data()),
                                                    DWORD(image.png.size()))) ||
                FAILED(factory->CreateDecoderFromStream(stream.Get(),
                                                        nullptr,
                                                        WICDecodeMetadataCacheOnLoad,
                                                        decoder.GetAddressOf())) ||
                FAILED(decoder->GetFrame(0, frame.GetAddressOf())) ||
                FAILED(frame->GetSize(&width, &height)) || width == 0 || height == 0 || width > 8192 ||
                height > 8192 || FAILED(factory->CreateFormatConverter(converter.GetAddressOf())) ||
                FAILED(converter->Initialize(frame.Get(),
                                             GUID_WICPixelFormat32bppRGBA,
                                             WICBitmapDitherTypeNone,
                                             nullptr,
                                             0,
                                             WICBitmapPaletteTypeCustom)))
            {
                return false;
            }
            // WIC's first row is the top row. glTF UV(0,0) also refers to that row: do NOT flip.
            pixels.resize(std::size_t(width) * height * 4);
            return SUCCEEDED(converter->CopyPixels(nullptr, width * 4, UINT(pixels.size()), pixels.data()));
        }
    } // namespace

    bool DecodePNG(const std::vector<unsigned char>& png,
                   int& width,
                   int& height,
                   std::vector<unsigned char>& pixels)
    {
        HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ComPtr<IWICImagingFactory> factory;
        UINT w = 0, h = 0;
        bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,
                                             nullptr,
                                             CLSCTX_INPROC_SERVER,
                                             IID_PPV_ARGS(factory.GetAddressOf()))) &&
                  Decode(factory.Get(), EmbeddedImage{png}, w, h, pixels);
        factory.Reset();
        if (SUCCEEDED(com))
        {
            CoUninitialize();
        }
        width = int(w);
        height = int(h);
        return ok;
    }

    bool TextureSet::Initialize(const Asset& asset, std::wstring& error)
    {
        Shutdown();
        linear.resize(asset.textures.size());
        color.resize(asset.textures.size());
        if (asset.images.empty())
        {
            return true;
        }
        HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        bool uninitialize = SUCCEEDED(com);
        ComPtr<IWICImagingFactory> factory;
        HRESULT created = CoCreateInstance(CLSID_WICImagingFactory,
                                           nullptr,
                                           CLSCTX_INPROC_SERVER,
                                           IID_PPV_ARGS(factory.GetAddressOf()));
        if (FAILED(created))
        {
            if (uninitialize)
            {
                CoUninitialize();
            }
            error = L"내장 PNG 디코더를 초기화할 수 없습니다.";
            return false;
        }
        GLint maximum = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximum);
        std::map<std::pair<int, bool>, GLuint> cache;
        bool ok = true;
        auto prepare = [&](int index, bool srgb)
        {
            if (index < 0 || !ok)
            {
                return;
            }
            auto& binding = srgb ? color[index] : linear[index];
            if (binding.image)
            {
                return;
            }
            const auto& texture = asset.textures[index];
            auto key = std::make_pair(texture.image, srgb);
            auto found = cache.find(key);
            if (found != cache.end())
            {
                binding.image = found->second;
            }
            else
            {
                ImageKey sharedKey{srgb, asset.images[texture.image].png};
                auto shared = sharedImages.find(sharedKey);
                if (shared != sharedImages.end())
                {
                    binding.image = shared->second.id;
                    ++shared->second.references;
                    images.push_back(binding.image);
                    cache.emplace(key, binding.image);
                    payloadBytes += shared->second.bytes;
                }
                else
                {
                    UINT width = 0, height = 0;
                    std::vector<unsigned char> pixels;
                    if (!Decode(factory.Get(), asset.images[texture.image], width, height, pixels) ||
                        width > UINT(maximum) || height > UINT(maximum))
                    {
                        ok = false;
                        error = L"내장 PNG 읽기 실패 또는 GPU 텍스처 크기 제한 초과입니다.";
                        return;
                    }
                    std::uint64_t previousBytes = payloadBytes;
                    GLuint image = 0;
                    glGenTextures(1, &image);
                    images.push_back(image);
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, image);
                    glBindSampler(0, 0);
                    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                    glTexImage2D(GL_TEXTURE_2D,
                                 0,
                                 srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8,
                                 GLsizei(width),
                                 GLsizei(height),
                                 0,
                                 GL_RGBA,
                                 GL_UNSIGNED_BYTE,
                                 pixels.data());
                    glGenerateMipmap(GL_TEXTURE_2D);
                    // Logical RGBA8 storage, not physical VRAM residency or driver overhead.
                    for (UINT w = width, h = height;; w = (std::max)(1U, w / 2), h = (std::max)(1U, h / 2))
                    {
                        payloadBytes += std::uint64_t(w) * h * 4;
                        if (w == 1 && h == 1)
                        {
                            break;
                        }
                    }
                    binding.image = image;
                    cache.emplace(key, image);
                    sharedImages.emplace(std::move(sharedKey),
                                         SharedImage{image, 1, payloadBytes - previousBytes});
                }
            }
            glGenSamplers(1, &binding.sampler);
            samplers.push_back(binding.sampler);
            glSamplerParameteri(binding.sampler, GL_TEXTURE_MIN_FILTER, texture.minFilter);
            glSamplerParameteri(binding.sampler, GL_TEXTURE_MAG_FILTER, texture.magFilter);
            glSamplerParameteri(binding.sampler, GL_TEXTURE_WRAP_S, texture.wrapS);
            glSamplerParameteri(binding.sampler, GL_TEXTURE_WRAP_T, texture.wrapT);
            if (glGetError() != GL_NO_ERROR)
            {
                ok = false;
                error = L"내장 텍스처의 GPU 업로드에 실패했습니다.";
            }
        };
        for (const auto& primitive : asset.primitives)
        {
            prepare(primitive.baseTexture, true);
            prepare(primitive.normalTexture, false);
            prepare(primitive.mrTexture, false);
        }
        factory.Reset();
        if (uninitialize)
        {
            CoUninitialize();
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (!ok)
        {
            Shutdown();
        }
        return ok;
    }

    void TextureSet::Shutdown()
    {
        for (GLuint image : images)
        {
            for (auto it = sharedImages.begin(); it != sharedImages.end(); ++it)
            {
                if (it->second.id == image)
                {
                    if (--it->second.references == 0)
                    {
                        glDeleteTextures(1, &image);
                        sharedImages.erase(it);
                    }
                    break;
                }
            }
        }
        for (GLuint sampler : samplers)
        {
            glDeleteSamplers(1, &sampler);
        }
        images.clear();
        samplers.clear();
        linear.clear();
        color.clear();
        payloadBytes = 0;
    }

    void TextureSet::Bind(const Primitive& primitive) const
    {
        int indices[3] = {primitive.baseTexture, primitive.normalTexture, primitive.mrTexture};
        for (int unit = 0; unit < 3; ++unit)
        {
            Binding binding;
            if (indices[unit] >= 0)
            {
                binding = unit == 0 ? color[indices[unit]] : linear[indices[unit]];
            }
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, binding.image);
            glBindSampler(unit, binding.sampler);
        }
    }

    std::uint64_t TextureSet::SharedPayloadBytes()
    {
        std::uint64_t bytes = 0;
        for (const auto& image : sharedImages)
        {
            bytes += image.second.bytes;
        }
        return bytes;
    }

    std::uint64_t TextureSet::PayloadBytes() const
    {
        return payloadBytes;
    }

    std::size_t TextureSet::ImageCount() const
    {
        return images.size();
    }
} // namespace skeletal
