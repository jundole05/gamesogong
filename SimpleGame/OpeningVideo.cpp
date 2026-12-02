#include "stdafx.h"
#include "OpeningVideo.h"
#include "TutorialRenderer.h"
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <vector>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")

namespace tutorial
{
    namespace
    {
        template <class T> void Release(T*& p)
        {
            if (p)
            {
                p->Release();
                p = nullptr;
            }
        }
    } // namespace

    struct OpeningVideo::Decoder
    {
        IMFSourceReader* reader = nullptr;
        bool started = false;
        UINT32 width = 0, height = 0;
        LONG stride = 0;
        LONGLONG nextTime = 0; // presentation time of the frame waiting in `pending` (100 ns units)
        bool hasPending = false, ended = false;
        std::vector<unsigned char> pending, pixels;
        GLuint texture = 0;
        bool dirty = false;

        ~Decoder()
        {
            Release(reader);
            if (texture)
            {
                glDeleteTextures(1, &texture);
            }
            if (started)
            {
                MFShutdown();
            }
        }

        // Read the next decoded frame into `pending`; false at the end of the stream or on error.
        bool ReadFrame()
        {
            DWORD flags = 0;
            LONGLONG time = 0;
            IMFSample* sample = nullptr;
            HRESULT hr = reader->ReadSample(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM),
                                            0,
                                            nullptr,
                                            &flags,
                                            &time,
                                            &sample);
            if (FAILED(hr) || (flags & MF_SOURCE_READERF_ENDOFSTREAM) || !sample)
            {
                Release(sample);
                return false;
            }
            IMFMediaBuffer* buffer = nullptr;
            bool ok = SUCCEEDED(sample->ConvertToContiguousBuffer(&buffer));
            BYTE* data = nullptr;
            DWORD length = 0;
            if (ok && SUCCEEDED(buffer->Lock(&data, nullptr, &length)))
            {
                size_t row = size_t(width) * 4;
                pending.resize(row * height);
                LONG pitch = stride != 0 ? stride : LONG(row);
                // Top-down rows; a negative stride means the buffer is stored bottom-up.
                for (UINT32 y = 0; y < height; ++y)
                {
                    const BYTE* src =
                        pitch > 0 ? data + size_t(y) * pitch : data + size_t(height - 1 - y) * size_t(-pitch);
                    if (size_t(src - data) + row <= length)
                    {
                        memcpy(pending.data() + y * row, src, row);
                    }
                }
                buffer->Unlock();
            }
            Release(buffer);
            Release(sample);
            nextTime = time;
            hasPending = ok;
            return ok;
        }
    };

    OpeningVideo::OpeningVideo() = default;

    OpeningVideo::~OpeningVideo() = default;

    bool OpeningVideo::Open(const std::wstring& path)
    {
        Stop();
        auto d = std::make_unique<Decoder>();
        if (path.empty() || FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE)))
        {
            return false;
        }
        d->started = true;
        IMFAttributes* attributes = nullptr;
        MFCreateAttributes(&attributes, 1);
        attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
        HRESULT hr = MFCreateSourceReaderFromURL(path.c_str(), attributes, &d->reader);
        Release(attributes);
        if (FAILED(hr))
        {
            return false;
        }
        IMFMediaType* type = nullptr;
        MFCreateMediaType(&type);
        type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
        hr = d->reader->SetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), nullptr, type);
        Release(type);
        IMFMediaType* actual = nullptr;
        if (FAILED(hr) ||
            FAILED(d->reader->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), &actual)))
        {
            return false;
        }
        MFGetAttributeSize(actual, MF_MT_FRAME_SIZE, &d->width, &d->height);
        UINT32 stride = 0;
        if (SUCCEEDED(actual->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride)))
        {
            d->stride = LONG(stride);
        }
        Release(actual);
        PROPVARIANT value;
        PropVariantInit(&value);
        if (SUCCEEDED(d->reader->GetPresentationAttribute(DWORD(MF_SOURCE_READER_MEDIASOURCE),
                                                          MF_PD_DURATION,
                                                          &value)))
        {
            duration = float(double(value.uhVal.QuadPart) / 1e7);
        }
        PropVariantClear(&value);
        if (d->width == 0 || d->height == 0 || !d->ReadFrame())
        {
            return false;
        }
        decoder = std::move(d);
        elapsed = 0;
        playing = true;
        return true;
    }

    void OpeningVideo::Update(float dt)
    {
        if (!playing)
        {
            return;
        }
        elapsed += dt;
        auto& d = *decoder;
        LONGLONG now = LONGLONG(double(elapsed) * 1e7);
        // Show the newest frame whose time has come; skip frames if the game fell behind.
        while (d.hasPending && d.nextTime <= now)
        {
            d.pixels.swap(d.pending);
            d.dirty = true;
            d.hasPending = false;
            if (!d.ReadFrame())
            {
                d.ended = true;
                break;
            }
        }
        if (d.ended && !d.hasPending && (duration <= 0 || elapsed >= duration))
        {
            Stop();
        }
    }

    void OpeningVideo::Draw(TutorialRenderer& renderer)
    {
        if (!playing)
        {
            return;
        }
        auto& d = *decoder;
        if (!d.texture)
        {
            glGenTextures(1, &d.texture);
            glBindTexture(GL_TEXTURE_2D, d.texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            // RGB32 leaves the fourth byte undefined; force an opaque alpha.
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);
            glTexImage2D(GL_TEXTURE_2D,
                         0,
                         GL_RGBA8,
                         GLsizei(d.width),
                         GLsizei(d.height),
                         0,
                         GL_BGRA,
                         GL_UNSIGNED_BYTE,
                         nullptr);
        }
        if (d.dirty && !d.pixels.empty())
        {
            glBindTexture(GL_TEXTURE_2D, d.texture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexSubImage2D(GL_TEXTURE_2D,
                            0,
                            0,
                            0,
                            GLsizei(d.width),
                            GLsizei(d.height),
                            GL_BGRA,
                            GL_UNSIGNED_BYTE,
                            d.pixels.data());
            d.dirty = false;
        }
        renderer.Rect(0, 0, 1280, 720, Color(0x000000));
        if (!d.pixels.empty())
        {
            renderer.TextureQuad(d.texture, 0, 0, 1280, 720);
        }
    }

    void OpeningVideo::Stop()
    {
        decoder.reset();
        playing = false;
    }
} // namespace tutorial
