"""Read-only layout/GDI audit. Does not build or execute the game."""
import ctypes as c
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main():
    inventory = (ROOT / 'SimpleGame/FirstLevelInventory.cpp').read_text(encoding='utf8')
    text = (ROOT / 'SimpleGame/TutorialRendererText.cpp').read_text(encoding='utf8')
    assert '(stats[2] - 40) / 2' in inventory and 'statColumnWidth - 16' in inventory
    assert 'x += width - MeasureText(shown, size).x' in text
    assert 'values[i], 16, Color(0xa7d2b5), true' in inventory
    layout = json.loads((ROOT / 'Resources/UI/Inventory_v001/inventory_layout_v001.json').read_text())
    sx, sy, sw, sh = layout['stats_box']
    column = (sw - 40) / 2
    assert column == 180 and [sx + 20 + (i + 1) * column - 16 for i in range(2)] == [334, 514]

    g = c.WinDLL('gdi32')
    g.AddFontResourceExW.argtypes = g.RemoveFontResourceExW.argtypes = [c.c_wchar_p, c.c_ulong, c.c_void_p]
    g.CreateCompatibleDC.argtypes = [c.c_void_p]
    g.CreateCompatibleDC.restype = c.c_void_p
    g.CreateFontW.argtypes = [c.c_int] * 5 + [c.c_ulong] * 8 + [c.c_wchar_p]
    g.CreateFontW.restype = c.c_void_p
    g.SelectObject.argtypes = [c.c_void_p, c.c_void_p]
    g.SelectObject.restype = c.c_void_p
    g.GetTextExtentPoint32W.argtypes = [c.c_void_p, c.c_wchar_p, c.c_int, c.c_void_p]
    g.DeleteObject.argtypes = g.DeleteDC.argtypes = [c.c_void_p]
    font_path = str(ROOT / 'Resources/Fonts/Galmuri11/Galmuri11.ttf')
    assert g.AddFontResourceExW(font_path, 16, None) > 0
    dc = g.CreateCompatibleDC(None)
    assert dc
    checks = 0
    try:
        for face in ('Galmuri11 Regular', 'Malgun Gothic'):
            font = g.CreateFontW(-11, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 3, 0, face)
            assert font
            old = g.SelectObject(dc, font)
            try:
                def width(value):
                    extent = (c.c_long * 2)()
                    assert g.GetTextExtentPoint32W(dc, value, len(value), c.byref(extent))
                    return extent[0] + 4

                def fit(value, available):
                    if width(value) <= available:
                        return value
                    while value and width(value + '…') > available:
                        value = value[:-1]
                    return value + '…'

                labels = ('공격력', '방어력', '최대 체력', '민첩', '힘', '공격 간격')
                for i, name in enumerate(labels):
                    left = sx + 20 + i % 2 * column
                    right = left + column - 16
                    assert width(name) <= column - 112
                    assert left + 26 + width(name) + 8 <= right - 62
                    for value in ('999', '1.25초', '2147483647', '-2147483648'):
                        shown = fit(value, 62)
                        origin = right - width(shown)
                        assert origin >= right - 62 and origin + width(shown) <= right
                        assert right <= sx + sw - 36
                        checks += 1
                for value in ('▲ 999', '▼ 999ms', '＝', '▲ 2147483647'):
                    assert width(fit(value, 62)) <= 62
                assert width(fit('× 2147483647', 226)) <= 226
                assert width(fit('24 / 24칸', 80)) <= 80
                assert width(fit('2,147,483,647', 108)) <= 108
            finally:
                g.SelectObject(dc, old)
                g.DeleteObject(font)
    finally:
        g.DeleteDC(dc)
        assert g.RemoveFontResourceExW(font_path, 16, None)
    print(json.dumps({'result': 'passed', 'stat_right_edges': [334, 514], 'numeric_cases': checks,
                      'fonts': ['Galmuri11 Regular', 'Malgun Gothic'],
                      'scope': 'independent GDI width/layout checks and source contracts',
                      'not_run': ['C++ build', 'game', 'visual clipping', 'click/drag regression']}, indent=2))


if __name__ == '__main__':
    main()
