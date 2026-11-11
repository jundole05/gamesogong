"""Read-only audio asset/build/wiring audit; does not build, decode, or play sound."""
from hashlib import sha256
import json
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
PROJECT = ROOT / "SimpleGame"
MANIFEST = ROOT / "Resources/Audio_v001/audio_manifest_v001.json"


def main():
    manifest = json.loads(MANIFEST.read_text(encoding="utf8"))
    music, effects = manifest["music"], manifest["sfx"]
    assert manifest["version"] == "audio_v001"
    assert (len(music), len(effects), sum(len(e["variants"]) for e in effects.values())) == (10, 29, 90)
    for key, track in music.items():
        data = (ROOT / track["file"]).read_bytes()
        assert sha256(data).hexdigest() == track["sha256"], key
        assert data.startswith(b"ID3") or (data[0] == 255 and data[1] & 224 == 224), key
        for rate in (44100, 48000, 96000):
            head, tail = (round(track[field] * rate) for field in ("sound_start_s", "sound_end_s"))
            assert 0 <= head < tail <= round(track["seconds"] * rate)
            duration, overlap = tail - head, 3 * rate
            assert duration > 2 * overlap
            starts = [i * (duration - overlap) for i in range(4)]
            assert all(a + duration - b == overlap for a, b in zip(starts, starts[1:]))
    for key, effect in effects.items():
        assert effect["min_interval_s"] >= 0 and 0 <= effect["pitch_jitter"] < 1
        for variant in effect["variants"]:
            data = (ROOT / variant["file"]).read_bytes()
            assert sha256(data).hexdigest() == variant["sha256"], key
            assert data.startswith(b"OggS") and b"\x01vorbis" in data[:8192], key

    paths = ("GameAudio.cpp", "FirstLevel.cpp", "FirstLevelWorld.cpp", "FirstLevelUI.cpp",
             "FirstLevelInventory.cpp")
    source = "\n".join((PROJECT / name).read_text(encoding="utf8") for name in paths)
    assert all(f'"{key}"' in source for key in (*music, *effects))
    assert not any(credit in source for credit in ("Kevin MacLeod", "incompetech.com", "Kenney"))
    for contract in ("VoiceLimit = 16", "MA_SOUND_FLAG_DECODE", "MA_SOUND_FLAG_STREAM",
                     "ma_sound_set_start_time_in_pcm_frames", "notifyPending && frame.empty()",
                     "ma_sound_set_stop_time_with_fade_in_pcm_frames", "key == 'm'",
                     "audio-settings.json", "MOVEFILE_REPLACE_EXISTING"):
        assert contract in source, contract
    backend = (PROJECT / "GameAudioBackend.c").read_text()
    assert backend.index("STB_VORBIS_HEADER_ONLY") < backend.index("MINIAUDIO_IMPLEMENTATION")
    assert "MA_NO_GENERATION" in (PROJECT / "GameAudioBackend.h").read_text()
    for name in ("SimpleGame.vcxproj", "SimpleGame.vcxproj.filters"):
        p = ET.parse(PROJECT / name)
        ns = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
        for item in ("GameAudio.cpp", "GameAudioBackend.c"):
            assert len(p.findall(f'.//m:ClCompile[@Include="{item}"]', ns)) == 1
    cmake = (ROOT / "CMakeLists.txt").read_text()
    assert "SimpleGame/GameAudio.cpp" in cmake and "SimpleGame/GameAudioBackend.c" in cmake
    assert "Resources/Audio_v001" in (PROJECT / "CopyRuntimeAssets.ps1").read_text()
    print("PASS: 100 original asset hashes and container signatures, 30 trim/loop fixtures, "
          "10 music + 29 SFX keys, build/deploy/settings contracts")
    print("Not run: C/C++ build, MP3/Vorbis decoding, playback, device/focus, runtime UI and save/reload.")


if __name__ == "__main__":
    main()
