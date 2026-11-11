#include "GameAudio.h"
#include "GameAudioBackend.h"
#include "ManifestJson.h"
#include "ResourceIO.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <random>
#include <thread>
#include <string_view>
#include <cstdint>

namespace tutorial
{
    namespace
    {
        constexpr char AudioManifest[] = "Resources/Audio_v001/audio_manifest_v001.json";
        constexpr size_t QueueLimit = 64;
        constexpr size_t VoiceLimit = 16;
        constexpr ma_uint32 EffectFlags = MA_SOUND_FLAG_NO_SPATIALIZATION;

        void AudioLog(const std::string& message)
        {
            OutputDebugStringA(("[audio] " + message + "\n").c_str());
        }

        float LinearGain(float db)
        {
            return std::pow(10.f, std::clamp(db, -80.f, 24.f) / 20.f);
        }

        std::wstring AudioPath(const ManifestJson& entry, const char* extension)
        {
            auto file = entry.At("file").String();
            std::string suffix(extension);
            if (file.find("Resources/Audio_v001/") != 0 || file.size() < suffix.size() ||
                file.compare(file.size() - suffix.size(), suffix.size(), suffix) != 0)
            {
                throw std::runtime_error("invalid audio path");
            }
            auto path = ResourceFile(file);
            if (path.empty())
            {
                throw std::runtime_error("unresolved audio path");
            }
            return path;
        }

        struct Engine
        {
            ma_engine handle{};
            bool ready = false;

            ~Engine()
            {
                if (ready)
                {
                    ma_engine_uninit(&handle);
                }
            }
        };

        struct Sound
        {
            ma_sound handle{};
            bool ready = false;

            ~Sound()
            {
                Reset();
            }

            void Reset()
            {
                if (ready)
                {
                    ma_sound_uninit(&handle);
                    ready = false;
                }
            }
        };

        struct Group
        {
            ma_sound_group handle{};
            bool ready = false;

            ~Group()
            {
                if (ready)
                {
                    ma_sound_group_uninit(&handle);
                }
            }

            bool Open(ma_engine& engine, ma_sound_group* parent = nullptr)
            {
                ready = ma_sound_group_init(&engine, MA_SOUND_FLAG_NO_SPATIALIZATION, parent, &handle) ==
                        MA_SUCCESS;
                return ready;
            }
        };

        struct Variant
        {
            Sound data;
            float gain = 1;
        };

        struct Effect
        {
            std::vector<std::unique_ptr<Variant>> variants;
            float interval = 0, jitter = 0;
            ma_uint64 previousFrame = 0;
            size_t previous = size_t(-1);
        };

        struct Voice
        {
            Sound sound;
            uint64_t serial = 0;
        };

        struct MusicEntry
        {
            std::wstring path;
            float start = 0, end = 0, gain = 1;
        };

        struct Mixer
        {
            Engine engine;
            Group musicBus, effectBus;
            std::map<std::string, MusicEntry> tracks;
            std::map<std::string, Effect> effects;
            std::array<Voice, VoiceLimit> voices;
            uint64_t serial = 0;
            std::mt19937 random{
                static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count())};

            bool Open()
            {
                auto config = ma_engine_config_init();
                config.channels = 2;
                config.defaultVolumeSmoothTimeInPCMFrames = 256;
                ma_result result = ma_engine_init(&config, &engine.handle);
                engine.ready = result == MA_SUCCESS;
                if (!engine.ready)
                {
                    AudioLog(std::string("device unavailable: ") + ma_result_description(result));
                    return false;
                }
                if (!musicBus.Open(engine.handle) || !effectBus.Open(engine.handle))
                {
                    AudioLog("could not initialize audio buses");
                    return false;
                }
                return true;
            }

            void Load(const std::atomic<bool>& stopping)
            {
                auto json = ManifestJson::Parse(ReadResource(AudioManifest));
                if (json.At("version").String() != "audio_v001")
                {
                    throw std::runtime_error("unsupported audio manifest version");
                }
                for (const auto& pair : json.At("music").object)
                {
                    try
                    {
                        const auto& item = pair.second;
                        MusicEntry entry{AudioPath(item, ".mp3"),
                                         item.At("sound_start_s").Number(),
                                         item.At("sound_end_s").Number(),
                                         LinearGain(item.At("gain_db").Number())};
                        if (!(entry.start >= 0 && entry.end - entry.start > 6 && entry.end <= 3600))
                        {
                            throw std::runtime_error("invalid loop bounds");
                        }
                        tracks.emplace(pair.first, std::move(entry));
                    }
                    catch (const std::exception& error)
                    {
                        AudioLog(pair.first + ": " + error.what());
                    }
                }
                for (const auto& pair : json.At("sfx").object)
                {
                    if (stopping)
                    {
                        return;
                    }
                    try
                    {
                        const auto& item = pair.second;
                        Effect effect;
                        effect.interval = std::clamp(item.At("min_interval_s").Number(), 0.f, 60.f);
                        effect.jitter = std::clamp(item.At("pitch_jitter").Number(), 0.f, .5f);
                        for (const auto& spec : item.At("variants").array)
                        {
                            if (stopping)
                            {
                                return;
                            }
                            try
                            {
                                auto variant = std::make_unique<Variant>();
                                auto path = AudioPath(spec, ".ogg");
                                variant->gain = LinearGain(spec.At("gain_db").Number());
                                auto result = ma_sound_init_from_file_w(
                                    &engine.handle,
                                    path.c_str(),
                                    MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_DEFAULT_ATTACHMENT | EffectFlags,
                                    nullptr,
                                    nullptr,
                                    &variant->data.handle);
                                variant->data.ready = result == MA_SUCCESS;
                                if (variant->data.ready)
                                {
                                    effect.variants.push_back(std::move(variant));
                                }
                                else
                                {
                                    AudioLog(spec.At("file").String() + ": " + ma_result_description(result));
                                }
                            }
                            catch (const std::exception& error)
                            {
                                AudioLog(pair.first + ": " + error.what());
                            }
                        }
                        if (!effect.variants.empty())
                        {
                            effects.emplace(pair.first, std::move(effect));
                        }
                    }
                    catch (const std::exception& error)
                    {
                        AudioLog(pair.first + ": " + error.what());
                    }
                }
            }

            void Apply(AudioSettings settings)
            {
                float master = settings.muted ? 0.f : settings.master / 100.f;
                ma_sound_group_set_volume(&musicBus.handle, master * settings.music / 100.f);
                ma_sound_group_set_volume(&effectBus.handle, master * settings.effects / 100.f);
            }

            void Play(const std::string& event, float gain, float pan)
            {
                auto found = effects.find(event);
                if (found == effects.end())
                {
                    return;
                }
                auto& effect = found->second;
                auto now = ma_engine_get_time_in_pcm_frames(&engine.handle);
                auto gap = ma_uint64(effect.interval * ma_engine_get_sample_rate(&engine.handle));
                if (effect.previous != size_t(-1) && now - effect.previousFrame < gap)
                {
                    return;
                }
                size_t count = effect.variants.size();
                bool exclude = count > 1 && effect.previous < count;
                size_t index = std::uniform_int_distribution<size_t>(0, count - 1 - size_t(exclude))(random);
                if (exclude && index >= effect.previous)
                {
                    ++index;
                }
                auto& variant = *effect.variants[index];
                auto slot = std::find_if(voices.begin(),
                                         voices.end(),
                                         [](const Voice& v)
                                         {
                                             return !v.sound.ready || !ma_sound_is_playing(&v.sound.handle);
                                         });
                if (slot == voices.end())
                {
                    slot = std::min_element(voices.begin(),
                                            voices.end(),
                                            [](const Voice& a, const Voice& b)
                                            {
                                                return a.serial < b.serial;
                                            });
                }
                slot->sound.Reset();
                auto& sound = slot->sound.handle;
                slot->sound.ready = ma_sound_init_copy(&engine.handle,
                                                       &variant.data.handle,
                                                       EffectFlags,
                                                       &effectBus.handle,
                                                       &sound) == MA_SUCCESS;
                if (!slot->sound.ready)
                {
                    AudioLog(event + ": could not create voice");
                    return;
                }
                ma_sound_set_volume(&sound, gain * variant.gain);
                ma_sound_set_pan(&sound, pan);
                if (effect.jitter > 0)
                {
                    ma_sound_set_pitch(
                        &sound,
                        std::uniform_real_distribution<float>(1 - effect.jitter, 1 + effect.jitter)(random));
                }
                if (ma_sound_start(&sound) == MA_SUCCESS)
                {
                    effect.previousFrame = now;
                    effect.previous = index;
                    slot->serial = ++serial;
                }
                else
                {
                    slot->sound.Reset();
                }
            }
        };
    } // namespace

    struct AudioSystem::State
    {
        std::atomic<bool> stopping{false}, accepting{true};
        std::mutex mutex;
        std::condition_variable wake;
        std::thread worker;
        std::vector<Request> inbox;
        AudioSettings desired;
        bool settingsDirty = true;

        void Run()
        {
            try
            {
                Mixer mixer;
                if (mixer.Open())
                {
                    mixer.Load(stopping);
                    std::vector<Request> requests;
                    while (!stopping)
                    {
                        AudioSettings settings;
                        bool apply = false;
                        {
                            std::unique_lock<std::mutex> lock(mutex);
                            wake.wait(lock,
                                      [&]
                                      {
                                          return stopping || settingsDirty || !inbox.empty();
                                      });
                            if (stopping)
                            {
                                break;
                            }
                            requests.swap(inbox);
                            settings = desired;
                            apply = settingsDirty;
                            settingsDirty = false;
                        }
                        if (apply)
                        {
                            mixer.Apply(settings);
                        }
                        for (const auto& request : requests)
                        {
                            mixer.Play(request.event, request.gain, request.pan);
                        }
                        requests.clear();
                    }
                }
            }
            catch (const std::exception& error)
            {
                AudioLog(error.what());
            }
            accepting = false;
        }
    };

    AudioSystem::AudioSystem() = default;

    AudioSystem::~AudioSystem()
    {
        Shutdown();
    }

    void AudioSystem::Initialize()
    {
        if (state)
        {
            return;
        }
        try
        {
            frame.reserve(QueueLimit);
            state = std::make_unique<State>();
            state->desired = settings;
            state->worker = std::thread(
                [s = state.get()]
                {
                    s->Run();
                });
        }
        catch (const std::exception& error)
        {
            state.reset();
            AudioLog(error.what());
        }
    }

    void AudioSystem::Shutdown()
    {
        if (state)
        {
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->stopping = true;
            }
            state->wake.notify_one();
            if (state->worker.joinable())
            {
                state->worker.join();
            }
            state.reset();
        }
        frame.clear();
        notifyPending = false;
    }

    void AudioSystem::Play(const char* event, float gain, float pan)
    {
        if (!state || !state->accepting || gain <= 0)
        {
            return;
        }
        if (std::string_view(event) == "notify")
        {
            notifyPending = true;
        }
        else if (frame.size() < QueueLimit)
        {
            frame.push_back({event, std::clamp(gain, 0.f, 1.f), std::clamp(pan, -.6f, .6f)});
        }
    }

    void AudioSystem::EndFrame()
    {
        if (state && state->accepting && (notifyPending || !frame.empty()))
        {
            if (notifyPending && frame.empty())
            {
                frame.push_back({"notify", 1, 0});
            }
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                for (auto& request : frame)
                {
                    if (state->inbox.size() == QueueLimit)
                    {
                        break;
                    }
                    state->inbox.push_back(std::move(request));
                }
            }
            state->wake.notify_one();
        }
        frame.clear();
        notifyPending = false;
    }

    void AudioSystem::SetSettings(AudioSettings value)
    {
        value.master = std::clamp(value.master, 0, 100);
        value.music = std::clamp(value.music, 0, 100);
        value.effects = std::clamp(value.effects, 0, 100);
        settings = value;
        if (state && state->accepting)
        {
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->desired = settings;
                state->settingsDirty = true;
            }
            state->wake.notify_one();
        }
    }

    AudioSystem& GameAudio()
    {
        static AudioSystem audio;
        return audio;
    }
} // namespace tutorial
