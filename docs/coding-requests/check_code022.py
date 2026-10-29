"""Read-only assets/source checks and private-process GDI font metrics; no game/build.

Requires Windows and fontTools for the font metadata/cmap audit.
"""

import contextlib
import ctypes as c
import hashlib
import io
import json
from pathlib import Path
import re
import runpy
import struct
import xml.etree.ElementTree as ET
import zlib
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]


def source(path):
    return (ROOT / 'SimpleGame' / path).read_text(encoding='utf-8-sig')


def font_size(value):
    return 11 if value <= 16 else 22 if value <= 27 else max(33, (value + 5) // 11 * 11)


def font_metrics(path):
    g = c.WinDLL('gdi32')
    g.AddFontResourceExW.argtypes = [c.c_wchar_p, c.c_uint, c.c_void_p]
    g.RemoveFontResourceExW.argtypes = g.AddFontResourceExW.argtypes
    g.CreateCompatibleDC.restype = c.c_void_p
    g.CreateFontW.argtypes = [c.c_int] * 5 + [c.c_uint] * 8 + [c.c_wchar_p]
    g.CreateFontW.restype = c.c_void_p
    g.SelectObject.argtypes = [c.c_void_p, c.c_void_p]
    g.SelectObject.restype = c.c_void_p
    g.GetTextFaceW.argtypes = [c.c_void_p, c.c_int, c.c_wchar_p]
    g.GetTextExtentPoint32W.argtypes = [c.c_void_p, c.c_wchar_p, c.c_int, c.c_void_p]
    g.DeleteObject.argtypes = g.DeleteDC.argtypes = [c.c_void_p]
    assert g.AddFontResourceExW(str(path), 16, None) > 0
    dc = g.CreateCompatibleDC(None)
    assert dc
    reports = []
    try:
        def measure(text, pixels):
            font = g.CreateFontW(-pixels, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 3, 0, 'Galmuri11 Regular')
            assert font
            old = g.SelectObject(dc, font)
            try:
                face = c.create_unicode_buffer(128)
                assert g.GetTextFaceW(dc, 128, face) and face.value == 'Galmuri11 Regular'
                extent = (c.c_long * 2)()
                assert g.GetTextExtentPoint32W(dc, text, len(text), c.byref(extent))
                return extent[0] + 4
            finally:
                g.SelectObject(dc, old)
                g.DeleteObject(font)
        # The longest equipment names, all six delta labels and the large coin balance fit their boxes.
        for grade in ('일반', '고급', '희귀', '영웅'):
            for variant in ('수호자', '추적자', '선봉'):
                for kind in ('검', '갑옷'):
                    assert measure(f'{grade} {variant}의 {kind}', 11) <= 214
        for label in ('공격력', '최대 체력', '방어력', '민첩', '힘', '공격 간격'):
            assert measure(label, 11) <= 88
        assert measure('▼ 999ms', 11) <= 60
        assert measure('2,147,483,647', 11) <= 108
        for text, width, size in [('인벤토리', 320, 26), ('캐릭터 장비', 340, 22),
                                  ('클릭: 장착·해제    드래그: 교체·정리    Q: 물약    I / Esc: 닫기', 940, 15),
                                  ('성장 목표 · 레벨 5와 능력치 배분', 284, 17)]:
            pixels = font_size(size)
            while pixels > 11 and measure(text, pixels) > width:
                pixels -= 11
            actual = measure(text, pixels)
            assert actual <= width
            reports.append({'text': text, 'font_px': pixels, 'advance_px': actual, 'box_width': width})
    finally:
        g.DeleteDC(dc)
        assert g.RemoveFontResourceExW(str(path), 16, None)
    return reports


def main():
    pngs = list((ROOT / 'Resources/UI').rglob('*.png'))
    for path in pngs:
        data = path.read_bytes()
        assert data[:8] == b'\x89PNG\r\n\x1a\n'
        at = 8
        while at < len(data):
            size = struct.unpack_from('>I', data, at)[0]
            assert zlib.crc32(data[at + 4:at + 8 + size]) & 0xffffffff == struct.unpack_from('>I', data, at + 8 + size)[0]
            at += size + 12
    atlas = json.loads((ROOT / 'Resources/UI/Inventory_v001/Atlas/items_atlas_v001.json').read_text())
    keys = [f'{kind}_{variant}_t{tier}' for kind in ('weapon', 'armor')
            for variant in ('guardian', 'tracker', 'vanguard') for tier in range(1, 5)]
    assert len(atlas['cells']) == 28 and all(k in atlas['cells'] for k in keys + ['coin', 'potion', 'herb', 'relic'])
    for x, y, w, h in atlas['cells'].values():
        assert x >= 0 and y >= 0 and w > 0 and h > 0 and x + w <= 1024 and y + h <= 512
    layout = json.loads((ROOT / 'Resources/UI/Inventory_v001/inventory_layout_v001.json').read_text())
    assert layout['canvas'] == [1280, 720] and len(layout['bag_cells']) == 24
    for i, (x, y, w, h) in enumerate(layout['bag_cells']):
        assert w == h == 80 and x >= 0 and y >= 0 and x + w <= 1280 and y + h <= 720
        for qx, qy, qw, qh in layout['bag_cells'][i + 1:]:
            assert x + w <= qx or qx + qw <= x or y + h <= qy or qy + qh <= y
    old = json.loads((ROOT / 'Resources/Game/WorldSet_v019/world_set_manifest_v019.json').read_text())['resources']
    new = json.loads((ROOT / 'Resources/Game/WorldSet_v020/world_set_manifest_v020.json').read_text())['resources']
    assert len(new) == 120 and all(new[k] == v for k, v in old.items())
    for key in keys:
        entry = new['loot_' + key]
        assert entry['kind'] == key.split('_')[0] and entry['tier'] == int(key[-1])
        assert entry['variant'] == ('guardian', 'tracker', 'vanguard').index(key.split('_')[1])
    with contextlib.redirect_stdout(io.StringIO()):
        audit = runpy.run_path(str(ROOT / 'docs/coding-requests/check_code002.py'),
                              init_globals={'MANIFEST_RELATIVE': 'Resources/Game/WorldSet_v020/world_set_manifest_v020.json'})
    assert len(audit['reports']) == 120
    font_path = ROOT / 'Resources/Fonts/Galmuri11/Galmuri11.ttf'
    assert hashlib.sha256(font_path.read_bytes()).hexdigest() == 'e24256f42e43713d2ea086a1e1669d78b968f5b3cc547e5c157f0606ffa5def1'
    license_path = font_path.with_name('LICENSE.txt')
    assert hashlib.sha256(license_path.read_bytes()).hexdigest() == '86a3ee9495f942f0243f18c103da9faca27adb88142613edb8bb852e56c892c1'
    font = TTFont(font_path)
    assert font['OS/2'].usWeightClass == 400 and any(n.nameID == 2 and n.toUnicode() == 'Regular' for n in font['name'].names)
    characters = set()
    for path in list((ROOT / 'SimpleGame').glob('*.cpp')) + list((ROOT / 'SimpleGame').glob('*.h')):
        try:
            text = path.read_text(encoding='utf-8-sig')
        except UnicodeDecodeError:
            text = path.read_text(encoding='cp949', errors='replace')
        for literal in re.findall(r'L"((?:[^"\\]|\\.)*)"', text):
            characters.update(ch for ch in literal if ord(ch) >= 32)
    assert not [ch for ch in characters if ord(ch) not in font.getBestCmap()]
    assert all(font_size(n) % 11 == 0 for n in range(1, 100))
    renderer = source('TutorialRenderer.cpp')
    text = source('TutorialRendererText.cpp')
    gamefont = source('GameFont.cpp')
    assert 'gameFont.Create(size)' in renderer and 'CreateFontW' not in renderer
    assert 'NONANTIALIASED_QUALITY' in gamefont and 'FW_NORMAL' in gamefont
    assert 'AddFontResourceExW' in gamefont and 'RemoveFontResourceExW' in gamefont and 'FR_PRIVATE' in gamefont
    assert 'TextureAtlas textAtlas{true}' in source('TutorialRenderer.h') and 'nearest ? GL_NEAREST' in source('TextureAtlas.cpp')
    assert 'std::round(x * sx)' in text and 'screenText = true' in text
    # Screen-space glyphs must still sample their own atlas region (not the entire atlas page).
    push = renderer.split('void TutorialRenderer::Push(')[1].split('if (renderQueue.empty()')[0]
    branch = push.split('if (!screenText)')[1].split('if (material == 0)')[0]
    assert branch.count('{') == branch.count('}')
    assert 'uv = activeRegion.origin' in push
    assert 'maxHeight' in text and 'size -= 11' in text
    inventory = source('FirstLevelInventory.cpp')
    assert 'ReadResource("Resources/UI/Inventory_v001/inventory_layout_v001.json")' in inventory
    assert 'preview.Equip(hovered)' in inventory and 'L"▲ "' in inventory and 'L"▼ "' in inventory and 'L"＝"' in inventory
    icon_body = inventory.split('void FirstLevel::DrawEquipmentIcon(')[1].split('void FirstLevel::DrawInventory(')[0]
    assert 'DrawActionIcon(' not in icon_body and 'renderer.ItemIcon(item.IconKey()' in icon_body
    world = source('WorldSet.cpp')
    assert 'world_set_manifest_v020.json' in world and 'LootResource(ItemKind kind' in world
    assert 'resources[fallback]->loaded ? fallback : -1' in world
    first = source('FirstLevel.cpp')
    assert 'worldSet.LootResource(drop.kind, drop.equipment)' in first and 'float yaw = float(spin >> 8)' in first
    copy = source('CopyWorldSet.ps1')
    assert 'Resources/UI' in copy and 'Resources/Fonts' in copy
    ns = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}
    for filename in ('SimpleGame.vcxproj', 'SimpleGame.vcxproj.filters'):
        project = ET.parse(ROOT / 'SimpleGame' / filename)
        for name in ('TutorialRendererImages.cpp', 'TutorialRendererText.cpp', 'GameFont.cpp'):
            assert len(project.findall(f'.//m:ClCompile[@Include="{name}"]', ns)) == 1
    print(json.dumps({'result': 'passed', 'pngs': len(pngs), 'icons': 28, 'bag_cells': 24, 'GLBs': 120,
                      'previous_resources_unchanged': 96, 'font': 'Galmuri11 Regular v2.40.4',
                      'covered_wide_literal_characters': len(characters), 'private_GDI_metrics': font_metrics(font_path),
                      'not_run': ['C++ build', 'game', 'actual clicks/drags', 'GPU missing-asset fallback',
                                  'in-game clipping/sharpness/screens', 'performance']}, ensure_ascii=False, indent=2))


if __name__ == '__main__':
    main()
