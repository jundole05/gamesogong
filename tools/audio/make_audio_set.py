"""Audio set v001: free professional music and sound effects picked for the game.

  python tools/audio/make_audio_set.py <download_dir>

<download_dir> holds what was downloaded by hand (see Resources/Audio_v001/README.md):
  music/<Title>.mp3                  Kevin MacLeod, incompetech.com, CC BY 4.0
  x/kenney_<pack>/...                Kenney audio packs, kenney.nl, CC0

The files are copied unchanged (no re-encoding, no generated sound). Loudness is
measured here and written to the manifest as a per-file gain, so the game can
play every music track at the same level and every effect at a level that suits
its event. Music start and end silence are measured for clean looping.
"""

import hashlib
import json
import os
import shutil
import sys

import numpy as np
import soundfile as sf

VERSION = "v001"
OUT = os.path.join("Resources", "Audio_" + VERSION)
MUSIC_RMS_DB = -20.0  # music target (RMS, dBFS)
SFX_PEAK_DB = -3.0  # effects are first set to this peak, then the event level applies

MUSIC = {
    "title": ("Teller of the Tales", "시작 화면"),
    "village_riverford": ("Thatched Villagers", "여울목"),
    "village_pinewatch": ("Achaidh Cheide", "솔바람 초소"),
    "village_amberfield": ("Folk Round", "황금들녘"),
    "village_mistharbor": ("Midnight Tale", "안개나루"),
    "village_emberhollow": ("Master of the Feast", "잿불골"),
    "field_day": ("Celtic Impulse", "필드(길과 들판)"),
    "field_quiet": ("Moorland", "필드(마을과 길에서 먼 곳)"),
    "combat": ("Five Armies", "전투"),
    "danger": ("Dark Walk", "약탈자·그림자 근처, 체력이 낮을 때"),
}

# event: (pack, [files], level dB after peak normalisation, description, min interval s)
SFX = {
    # combat
    "sword_swing": ("rpg-audio", ["knifeSlice.ogg", "knifeSlice2.ogg"], -4, "검 휘두르기(공격 시작)", 0.0),
    "sword_draw": ("rpg-audio", ["drawKnife1.ogg", "drawKnife2.ogg", "drawKnife3.ogg"], -8, "검 뽑기(전투 시작)", 1.0),
    "hit_flesh": ("impact-sounds", ["impactPunch_medium_00%d.ogg" % i for i in range(5)], -2,
                  "적을 벰(늑대·슬라임·그림자)", 0.0),
    "hit_armour": ("impact-sounds", ["impactPlate_medium_00%d.ogg" % i for i in range(5)], -4, "갑옷 입은 적을 벰(약탈자)",
                   0.0),
    "player_hurt": ("impact-sounds", ["impactPunch_heavy_00%d.ogg" % i for i in range(5)], -1, "플레이어가 맞음", 0.15),
    "enemy_defeat": ("impact-sounds", ["impactSoft_heavy_00%d.ogg" % i for i in range(5)], -2, "적 쓰러짐", 0.0),
    "dodge": ("rpg-audio", ["cloth1.ogg", "cloth2.ogg", "cloth3.ogg", "cloth4.ogg"], -3, "회피(구르기)", 0.0),
    # footsteps (played on the walk/run cycle contacts)
    "step_grass": ("impact-sounds", ["footstep_grass_00%d.ogg" % i for i in range(5)], -14, "발소리: 풀밭", 0.0),
    "step_dirt": ("rpg-audio", ["footstep0%d.ogg" % i for i in range(10)], -16, "발소리: 흙길", 0.0),
    "step_stone": ("impact-sounds", ["footstep_concrete_00%d.ogg" % i for i in range(5)], -15, "발소리: 돌길·광장", 0.0),
    "step_wood": ("impact-sounds", ["footstep_wood_00%d.ogg" % i for i in range(5)], -15, "발소리: 나무 다리·부두", 0.0),
    # items
    "pickup_coin": ("rpg-audio", ["handleCoins.ogg", "handleCoins2.ogg"], -5, "금화 줍기", 0.0),
    "pickup_item": ("rpg-audio", ["handleSmallLeather.ogg", "handleSmallLeather2.ogg"], -6, "약초·유물·장비 줍기", 0.0),
    "pickup_weapon": ("impact-sounds", ["impactMetal_light_00%d.ogg" % i for i in range(5)], -8, "무기 전리품 줍기", 0.0),
    "potion_use": ("impact-sounds", ["impactGlass_light_00%d.ogg" % i for i in range(5)], -6, "물약 마시기", 0.3),
    "equip": ("rpg-audio", ["beltHandle1.ogg", "beltHandle2.ogg", "clothBelt.ogg", "clothBelt2.ogg"], -4,
              "장비 장착·해제", 0.0),
    "item_drop": ("rpg-audio", ["dropLeather.ogg"], -5, "아이템 버리기", 0.0),
    "door": ("rpg-audio", ["doorOpen_1.ogg", "doorOpen_2.ogg"], -6, "건물 문(상호작용)", 0.5),
    # interface
    "ui_open": ("interface-sounds", ["open_001.ogg", "open_002.ogg"], -8, "인벤토리·창 열기", 0.0),
    "ui_close": ("interface-sounds", ["close_001.ogg", "close_002.ogg"], -8, "인벤토리·창 닫기", 0.0),
    "ui_click": ("interface-sounds", ["click_001.ogg", "click_002.ogg"], -10, "버튼·칸 클릭", 0.0),
    "ui_hover": ("interface-sounds", ["tick_001.ogg", "tick_002.ogg"], -20, "마우스 올림(칸이 바뀔 때만)", 0.05),
    "ui_error": ("interface-sounds", ["error_004.ogg"], -10, "할 수 없는 동작(가방 가득 참 등)", 0.2),
    "dialogue_next": ("interface-sounds", ["select_002.ogg"], -14, "대화 넘기기", 0.0),
    "dialogue_open": ("rpg-audio", ["bookOpen.ogg"], -8, "NPC와 대화 시작", 0.0),
    "quest_accept": ("rpg-audio", ["bookFlip2.ogg"], -8, "퀘스트 받기", 0.0),
    "quest_complete": ("interface-sounds", ["confirmation_002.ogg"], -5, "퀘스트 완료", 0.0),
    "level_up": ("interface-sounds", ["confirmation_004.ogg"], -3, "레벨 업", 0.0),
    "notify": ("interface-sounds", ["question_001.ogg"], -12, "알림 문구", 0.5),
}

PACK_DIRS = {"rpg-audio": "kenney_rpg-audio", "impact-sounds": "kenney_impact-sounds",
             "interface-sounds": "kenney_interface-sounds"}


def find(root, name):
    for d, _, files in os.walk(root):
        if name in files:
            return os.path.join(d, name)
    raise FileNotFoundError(name)


def db(x):
    return 20 * np.log10(max(x, 1e-9))


def mono(path):
    data, rate = sf.read(path, always_2d=True, dtype="float32")
    return data.mean(axis=1), rate


def sha(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def main():
    src = os.path.abspath(sys.argv[1])
    os.makedirs(os.path.join(OUT, "Music"), exist_ok=True)
    os.makedirs(os.path.join(OUT, "Sfx"), exist_ok=True)
    os.makedirs(os.path.join(OUT, "Licenses"), exist_ok=True)
    manifest = {"version": "audio_" + VERSION, "music": {}, "sfx": {},
                "levels": {"music_rms_db": MUSIC_RMS_DB, "sfx_peak_db": SFX_PEAK_DB}}

    for key, (title, where) in MUSIC.items():
        name = key + ".mp3"
        dst = os.path.join(OUT, "Music", name)
        shutil.copyfile(os.path.join(src, "music", title + ".mp3"), dst)
        x, rate = mono(dst)
        loud = np.abs(x) > 10 ** (-50 / 20)
        start = int(np.argmax(loud))
        end = len(x) - int(np.argmax(loud[::-1]))
        body = x[start:end]
        rms = float(np.sqrt(np.mean(body.astype(np.float64) ** 2)))
        manifest["music"][key] = {
            "file": "Resources/Audio_%s/Music/%s" % (VERSION, name), "title": title, "composer": "Kevin MacLeod",
            "use": where, "seconds": round(len(x) / rate, 3), "sound_start_s": round(start / rate, 3),
            "sound_end_s": round(end / rate, 3),
            # never boost past -1 dBFS peak
            "gain_db": round(min(MUSIC_RMS_DB - db(rms), -1.0 - db(float(np.abs(x).max()))), 2),
            "peak_db": round(db(float(np.abs(x).max())), 2), "license": "CC BY 4.0", "sha256": sha(dst)}
        print("music", key, manifest["music"][key]["gain_db"], flush=True)

    for event, (pack, files, level, desc, gap) in SFX.items():
        variants = []
        for f in files:
            name = event + "_" + os.path.splitext(f)[0] + ".ogg"
            dst = os.path.join(OUT, "Sfx", name)
            shutil.copyfile(find(os.path.join(src, "x", PACK_DIRS[pack]), f), dst)
            x, rate = mono(dst)
            peak = float(np.abs(x).max())
            variants.append({"file": "Resources/Audio_%s/Sfx/%s" % (VERSION, name), "source": "Kenney %s/%s" % (pack, f),
                             "seconds": round(len(x) / rate, 3), "gain_db": round(SFX_PEAK_DB - db(peak) + level, 2),
                             "sha256": sha(dst)})
        manifest["sfx"][event] = {"use": desc, "variants": variants, "min_interval_s": gap,
                                  "pitch_jitter": 0.0 if event.startswith(("ui_", "dialogue", "quest", "level", "notify"))
                                  else 0.06, "license": "CC0 1.0"}
    for pack, d in PACK_DIRS.items():
        shutil.copyfile(find(os.path.join(src, "x", d), "License.txt"),
                        os.path.join(OUT, "Licenses", "kenney_" + pack + "_License.txt"))
    with open(os.path.join(OUT, "audio_manifest_" + VERSION + ".json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=2)
    print("AUDIO_DONE", len(manifest["music"]), sum(len(e["variants"]) for e in manifest["sfx"].values()))


if __name__ == "__main__":
    main()
