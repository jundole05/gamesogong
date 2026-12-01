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

        std::wstring SettingsPath()
        {
            auto root = ExecutableDirectory();
            return root.empty() ? std::wstring{} : root + L"/audio-settings.json";
        }

        int VolumeStep(float value)
        {
            return int(std::lround(std::clamp(value, 0.f, 100.f) / 10.f)) * 10;
        }

        GameSettings LoadSettings()
        {
            auto path = SettingsPath();
            if (path.empty())
            {
                return {};
            }
            std::ifstream input(path.c_str(), std::ios::binary);
            if (!input)
            {
                return {};
            }
            try
            {
                char bytes[4097];
                input.read(bytes, sizeof(bytes));
                auto size = input.gcount();
                if (input.bad() || size <= 0 || size >= std::streamsize(sizeof(bytes)))
                {
                    throw std::runtime_error("invalid settings file size");
                }
                auto json = ManifestJson::Parse(std::string(bytes, size_t(size)));
                const auto& muted = json.At("muted");
                if (muted.type != ManifestJson::Type::Boolean)
                {
                    throw std::runtime_error("invalid mute setting");
                }
                GameSettings value{VolumeStep(json.At("master").Number()),
                                   VolumeStep(json.At("music").Number()),
                                   VolumeStep(json.At("effects").Number()),
                                   muted.boolean};
                auto readOptional = [&](const char* key, bool& setting)
                {
                    auto found = json.object.find(key);
                    if (found != json.object.end() && found->second.type == ManifestJson::Type::Boolean)
                    {
                        setting = found->second.boolean;
                    }
                };
                readOptional("screen_shake", value.screenShake);
                readOptional("damage_numbers", value.damageNumbers);
                auto readChoice = [&](const char* key, int& setting, int count)
                {
                    auto found = json.object.find(key);
                    if (found != json.object.end() && found->second.type == ManifestJson::Type::Number)
                    {
                        setting = std::clamp(int(found->second.Number()), 0, count);
                    }
                };
                readChoice("new_game_cutscene", value.newGameCutscene, 2);
                readChoice("continue_cutscene", value.continueCutscene, 3);
                return value;
            }
            catch (const std::exception& error)
            {
                AudioLog(std::string("using default settings: ") + error.what());
                return {};
            }
        }

        void SaveSettings(const GameSettings& settings)
        {
            auto path = SettingsPath();
            if (path.empty())
            {
                return;
            }
            auto temporary = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
            std::ofstream output(temporary.c_str(), std::ios::binary | std::ios::trunc);
            output << "{\"master\":" << settings.master << ",\"music\":" << settings.music
                   << ",\"effects\":" << settings.effects
                   << ",\"muted\":" << (settings.muted ? "true" : "false")
                   << ",\"screen_shake\":" << (settings.screenShake ? "true" : "false")
                   << ",\"damage_numbers\":" << (settings.damageNumbers ? "true" : "false")
                   << ",\"new_game_cutscene\":" << settings.newGameCutscene
                   << ",\"continue_cutscene\":" << settings.continueCutscene << "}\n";
            output.close();
            if (!output || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
            {
                DeleteFileW(temporary.c_str());
                AudioLog("could not save settings");
            }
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

        struct MusicPlayback
        {
            Group gain;
            std::array<Sound, 2> streams;
            ma_uint64 sourceStart = 0, duration = 0, overlap = 0, begin = 0, retireAt = 0;
            std::array<ma_uint64, 2> ends{};
            int current = 0;

            bool Prepare(int slot, ma_engine& engine, const MusicEntry& entry)
            {
                auto& stream = streams[slot];
                stream.Reset();
                auto config = ma_sound_config_init_2(&engine);
                config.pFilePathW = entry.path.c_str();
                config.pInitialAttachment = &gain.handle;
                config.flags =
                    MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_NO_PITCH | MA_SOUND_FLAG_NO_SPATIALIZATION;
                config.initialSeekPointInPCMFrames = sourceStart;
                auto result = ma_sound_init_ex(&engine, &config, &stream.handle);
                stream.ready = result == MA_SUCCESS;
                if (!stream.ready)
                {
                    return false;
                }
                ma_uint64 length = 0;
                if (ma_sound_get_length_in_pcm_frames(&stream.handle, &length) == MA_SUCCESS)
                {
                    if (length <= sourceStart + 2 * overlap)
                    {
                        return false;
                    }
                    duration = (std::min)(duration, length - sourceStart);
                }
                return true;
            }

            bool Open(ma_engine& engine, ma_sound_group& parent, const MusicEntry& entry)
            {
                if (!gain.Open(engine, &parent))
                {
                    return false;
                }
                auto rate = ma_engine_get_sample_rate(&engine);
                sourceStart = ma_uint64(std::llround(entry.start * rate));
                duration = ma_uint64(std::llround(entry.end * rate)) - sourceStart;
                overlap = ma_uint64(rate) * 3;
                ma_sound_group_set_volume(&gain.handle, entry.gain);
                return Prepare(0, engine, entry) && Prepare(1, engine, entry);
            }

            void Schedule(int slot, ma_uint64 start, bool fadeIn)
            {
                auto& sound = streams[slot].handle;
                ends[slot] = start + duration;
                ma_sound_set_start_time_in_pcm_frames(&sound, start);
                if (fadeIn)
                {
                    ma_sound_set_fade_start_in_pcm_frames(&sound, 0, 1, overlap, start);
                }
                ma_sound_start(&sound);
            }

            void Begin(ma_uint64 start, ma_uint64 fade)
            {
                begin = start;
                if (fade)
                {
                    ma_sound_set_fade_start_in_pcm_frames(&gain.handle, 0, 1, fade, start);
                }
                Schedule(0, start, false);
                Schedule(1, ends[0] - overlap, true);
                ma_sound_set_stop_time_with_fade_in_pcm_frames(&streams[0].handle, ends[0], overlap);
            }

            void Retire(ma_uint64 start, ma_uint64 fade)
            {
                retireAt = start + fade;
                ma_sound_set_fade_start_in_pcm_frames(&gain.handle, -1, 0, fade, start);
            }

            bool Advance(ma_engine& engine, const MusicEntry& entry, ma_uint64 now)
            {
                if (now < ends[current])
                {
                    return true;
                }
                int finished = current;
                current = 1 - current;
                // The new stream's fade-in has completed; its fader can now schedule the next fade-out.
                if (!Prepare(finished, engine, entry))
                {
                    return false;
                }
                auto next = ends[current] - overlap;
                if (ma_engine_get_time_in_pcm_frames(&engine) >= next)
                {
                    return false;
                }
                Schedule(finished, next, true);
                ma_sound_set_stop_time_with_fade_in_pcm_frames(&streams[current].handle,
                                                               ends[current],
                                                               overlap);
                return true;
            }
        };

        struct Mixer
        {
            Engine engine;
            Group musicBus, effectBus;
            std::map<std::string, MusicEntry> tracks;
            std::map<std::string, Effect> effects;
            std::array<Voice, VoiceLimit> voices;
            std::unique_ptr<MusicPlayback> activeMusic;
            std::vector<std::unique_ptr<MusicPlayback>> retiring;
            std::string selectedMusic;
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

            void Apply(GameSettings settings, bool ducked)
            {
                float master = settings.muted ? 0.f : settings.master / 100.f;
                ma_sound_group_set_volume(&musicBus.handle,
                                          master * settings.music / 100.f *
                                              (ducked ? LinearGain(-8.f) : 1.f));
                ma_sound_group_set_volume(&effectBus.handle, master * settings.effects / 100.f);
            }

            void UpdateMusic(const std::string& wanted, bool immediate)
            {
                auto now = ma_engine_get_time_in_pcm_frames(&engine.handle);
                retiring.erase(std::remove_if(retiring.begin(),
                                              retiring.end(),
                                              [now](const auto& item)
                                              {
                                                  return item->retireAt <= now;
                                              }),
                               retiring.end());
                if (activeMusic && !activeMusic->Advance(engine.handle, tracks.at(selectedMusic), now))
                {
                    AudioLog(selectedMusic + ": loop stream failed");
                    activeMusic.reset();
                }
                if (!immediate && (wanted == selectedMusic || retiring.size() >= 2))
                {
                    return;
                }

                std::unique_ptr<MusicPlayback> next;
                auto found = tracks.find(wanted);
                if (found != tracks.end())
                {
                    next = std::make_unique<MusicPlayback>();
                    if (!next->Open(engine.handle, musicBus.handle, found->second))
                    {
                        AudioLog(wanted + ": could not open music stream");
                        next.reset();
                    }
                }
                auto rate = ma_engine_get_sample_rate(&engine.handle);
                auto fade = immediate ? 0 : ma_uint64(rate) * 2;
                now = ma_engine_get_time_in_pcm_frames(&engine.handle);
                auto start = immediate ? now : now + rate / 20;
                if (immediate)
                {
                    retiring.clear();
                }
                else if (activeMusic && activeMusic->begin <= now)
                {
                    activeMusic->Retire(start, fade);
                    retiring.push_back(std::move(activeMusic));
                }
                activeMusic = std::move(next);
                selectedMusic = wanted;
                if (activeMusic)
                {
                    activeMusic->Begin(start, fade);
                }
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
        GameSettings desired;
        bool settingsDirty = true, ducked = false, immediateMusic = false;
        std::string wantedMusic;

        void Run()
        {
            try
            {
                Mixer mixer;
                if (mixer.Open())
                {
                    mixer.Load(stopping);
                    std::vector<Request> requests;
                    std::string music;
                    while (!stopping)
                    {
                        GameSettings settings;
                        bool apply = false, duck = false, immediate = false;
                        {
                            std::unique_lock<std::mutex> lock(mutex);
                            wake.wait_for(lock,
                                          std::chrono::milliseconds(15),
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
                            music = wantedMusic;
                            immediate = immediateMusic;
                            immediateMusic = false;
                            duck = ducked;
                            apply = settingsDirty;
                            settingsDirty = false;
                        }
                        if (apply)
                        {
                            mixer.Apply(settings, duck);
                        }
                        for (const auto& request : requests)
                        {
                            mixer.Play(request.event, request.gain, request.pan);
                        }
                        requests.clear();
                        mixer.UpdateMusic(music, immediate);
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
            settings = LoadSettings();
            frame.reserve(QueueLimit);
            state = std::make_unique<State>();
            state->desired = settings;
            state->wantedMusic = musicKey;
            state->ducked = musicDucked;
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
        musicKey.clear();
        musicDucked = false;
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

    void AudioSystem::SetMusic(const char* track, bool ducked, bool immediate)
    {
        if (musicKey != track && std::string_view(track) == "combat")
        {
            Play("sword_draw");
        }
        if (!immediate && musicKey == track && musicDucked == ducked)
        {
            return;
        }
        musicKey = track;
        musicDucked = ducked;
        if (!state || !state->accepting)
        {
            return;
        }
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->wantedMusic = musicKey;
            state->immediateMusic = immediate;
            state->ducked = musicDucked;
            state->settingsDirty = true;
        }
        state->wake.notify_one();
    }

    void AudioSystem::SetSettings(GameSettings value)
    {
        value.master = VolumeStep(float(value.master));
        value.music = VolumeStep(float(value.music));
        value.effects = VolumeStep(float(value.effects));
        bool audioChanged = settings.master != value.master || settings.music != value.music ||
                            settings.effects != value.effects || settings.muted != value.muted;
        if (!audioChanged && settings.screenShake == value.screenShake &&
            settings.damageNumbers == value.damageNumbers)
        {
            return;
        }
        settings = value;
        if (audioChanged && state && state->accepting)
        {
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->desired = settings;
                state->settingsDirty = true;
            }
            state->wake.notify_one();
        }
        SaveSettings(settings);
    }

    AudioSystem& GameAudio()
    {
        static AudioSystem audio;
        return audio;
    }
} // namespace tutorial
