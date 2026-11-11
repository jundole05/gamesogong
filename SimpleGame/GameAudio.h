#pragma once

#include <memory>
#include <string>
#include <vector>

namespace tutorial
{
    struct AudioSettings
    {
        int master = 80, music = 60, effects = 80;
        bool muted = false;
    };

    class AudioSystem
    {
    public:
        AudioSystem();
        ~AudioSystem();
        AudioSystem(const AudioSystem&) = delete;
        AudioSystem& operator=(const AudioSystem&) = delete;

        void Initialize();
        void Shutdown();
        void Play(const char* event, float gain = 1, float pan = 0);
        void EndFrame();
        void SetMusic(const char* track, bool ducked);
        void SetSettings(AudioSettings value);

        const AudioSettings& Settings() const
        {
            return settings;
        }

    private:
        struct Request
        {
            std::string event;
            float gain, pan;
        };
        struct State;
        std::unique_ptr<State> state;
        std::vector<Request> frame;
        bool notifyPending = false;
        AudioSettings settings;
        std::string musicKey;
        bool musicDucked = false;
    };

    AudioSystem& GameAudio();
} // namespace tutorial
