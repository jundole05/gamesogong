#pragma once

#include <memory>
#include <string>

namespace tutorial
{
    class TutorialRenderer;

    // Plays the silent opening film (H.264 MP4) with Media Foundation into an OpenGL texture.
    // Any failure (missing file, no decoder) simply ends playback so the title screen appears.
    class OpeningVideo
    {
    public:
        OpeningVideo();
        ~OpeningVideo();
        OpeningVideo(const OpeningVideo&) = delete;
        OpeningVideo& operator=(const OpeningVideo&) = delete;

        bool Open(const std::wstring& path);
        void Update(float dt);
        void Draw(TutorialRenderer& renderer);
        void Stop();

        bool Playing() const
        {
            return playing;
        }

        float Elapsed() const
        {
            return elapsed;
        }

        float Duration() const
        {
            return duration;
        }

    private:
        struct Decoder;
        std::unique_ptr<Decoder> decoder;
        bool playing = false;
        float elapsed = 0, duration = 0;
    };
} // namespace tutorial
