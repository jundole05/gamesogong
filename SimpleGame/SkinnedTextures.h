#pragma once

#include "SkinnedAsset.h"
#include "Dependencies/glew.h"

namespace skeletal
{
    bool DecodePNG(const std::vector<unsigned char>& png,
                   int& width,
                   int& height,
                   std::vector<unsigned char>& pixels);

    // One set per loaded GLB, shared by every test character. No persistent disk cache.
    class TextureSet
    {
    public:
        bool Initialize(const Asset& asset, std::wstring& error);
        void Shutdown();
        void Bind(const Primitive& primitive) const;
        std::uint64_t PayloadBytes() const;
        std::size_t ImageCount() const;
        static std::uint64_t SharedPayloadBytes();

    private:
        struct Binding
        {
            GLuint image = 0, sampler = 0;
        };

        std::vector<GLuint> images, samplers;
        std::vector<Binding> linear, color;
        std::uint64_t payloadBytes = 0;
    };
} // namespace skeletal
