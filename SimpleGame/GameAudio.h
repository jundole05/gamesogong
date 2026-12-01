#pragma once

#include <memory>
#include <string>
#include <vector>

namespace tutorial
{
    struct GameSettings
    {
        int master = 80, music = 60, effects = 80;
        bool muted = false;
        bool screenShake = true;
        bool damageNumbers = true;
        int newGameCutscene = 1;  // 0 off, 1..2 variants
        int continueCutscene = 1; // 0 off, 1..3 variants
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
        void SetMusic(const char* track, bool ducked, bool immediate = false);
        void SetSettings(GameSettings value);

        const GameSettings& Settings() const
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
        GameSettings settings;
        std::string musicKey;
        bool musicDucked = false;
    };

    AudioSystem& GameAudio();
} // namespace tutorial
