"""Read-only source/build-graph/coordinate checks; no compiler or game is invoked."""
from pathlib import Path
import hashlib
import json
import math
import re
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
NS = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}


def main():
    dependencies = ROOT / 'SimpleGame/Dependencies'
    lock = json.loads((dependencies / 'source-lock.json').read_text())
    count = 0
    for library in lock['dependencies']:
        for name, digest in library['files'].items():
            data = (dependencies / library['name'] / name).read_bytes()
            assert hashlib.sha256(data).hexdigest() == digest, name
            count += 1
    assert count == 1893
    native = ET.parse(ROOT / 'SimpleGame/SimpleGame.vcxproj')
    vendor = ET.parse(ROOT / 'SimpleGame/WindowDependencies.vcxproj')
    sources = [entry.attrib['Include'].replace('\\', '/')
               for entry in native.findall('.//m:ClCompile[@Include]', NS)]
    cmake = (ROOT / 'CMakeLists.txt').read_text()
    cmake_sources = re.findall(r'^\s+SimpleGame/([^\s]+\.(?:cpp|c))$', cmake, re.M)
    assert set(sources) == set(cmake_sources) and len(sources) == len(set(sources))
    assert all((ROOT / 'SimpleGame' / name).is_file() for name in sources)
    for link in native.findall('.//m:AdditionalDependencies', NS):
        assert 'freeglut' not in link.text and 'glew32' not in link.text
        assert 'opengl32.lib' in link.text
    assert len(native.findall('.//m:ProjectReference[@Include="WindowDependencies.vcxproj"]', NS)) == 1
    vendor_sources = {entry.attrib['Include'].replace('\\', '/')
                      for entry in vendor.findall('.//m:ClCompile[@Include]', NS)}
    upstream = (dependencies / 'glfw/src/CMakeLists.txt').read_text()
    common = upstream.split('if (APPLE)')[0]
    os_shared = upstream.split('elseif (WIN32)')[1].split('else()')[0]
    windows = upstream.split('if (GLFW_BUILD_WIN32)')[1].split('endif()')[0]
    required = {'Dependencies/glfw/src/' + name for name in re.findall(r'\b\w+\.c\b', common + os_shared + windows)}
    required.add('Dependencies/glew/src/glew.c')
    assert vendor_sources == required and len(required) == 22
    assert len(vendor.findall('.//m:ProjectConfiguration', NS)) == 4
    for project in (native, vendor):
        runtimes = [item.text for item in project.findall('.//m:RuntimeLibrary', NS)]
        assert 'MultiThreaded' in runtimes and 'MultiThreadedDebug' in runtimes
    assert 'MultiThreaded$<$<CONFIG:Debug>:Debug>' in cmake
    assert 'add_subdirectory(SimpleGame/Dependencies/glfw EXCLUDE_FROM_ALL)' in cmake
    assert 'CopyRuntimeAssets.ps1' in cmake and 'add_dependencies(SimpleGame copy_runtime_assets)' in cmake
    assert 'FetchContent' not in cmake and 'ExternalProject' not in cmake
    solution = (ROOT / 'SimpleGame.sln').read_text()
    assert solution.count('"WindowDependencies",') == 1
    assert solution.count('{9E211580-157E-4D22-9319-EF78A6509210}.') == 8
    entry = (ROOT / 'SimpleGame/SimpleGame.cpp').read_text(encoding='utf8')
    assert 'glut' not in entry.lower()
    for token in ('GLFW_OPENGL_CORE_PROFILE', 'glfwSwapInterval(swapInterval)', 'SetProcessDPIAware()',
                  'glfwSetFramebufferSizeCallback', 'glfwGetWindowSize', 'glfwGetFramebufferSize',
                  'GLFW_REPEAT', 'pressedKeys[key]', 'glfwSetWindowFocusCallback',
                  'firstLevel.Update((std::min)(dt, .05f))', 'WorldInterval', 'glfwWaitEventsTimeout',
                  'glfwSwapBuffers(window)', 'GLFW_MOUSE_BUTTON_LEFT', 'glfwGetCursorPos'):
        assert token in entry, token
    assert entry.index('Close();\n    DestroyWindow();') > entry.index('while (!glfwWindowShouldClose')
    close = entry.split('void Close()')[1].split('void DestroyWindow()')[0]
    assert close.index('renderer.DrainGPUQueries()') < close.index('renderer.Shutdown()')
    assert close.index('renderer.Shutdown()') < close.index('PerformanceProfiler::Get().Shutdown()')
    assert 'int(std::floor(x * framebufferWidth / w))' in entry
    assert 'int(std::floor(y * framebufferHeight / h))' in entry
    for path in list((ROOT / 'SimpleGame').glob('*.cpp')) + list((ROOT / 'SimpleGame').glob('*.h')):
        path.read_text(encoding='utf-8-sig')
    font = (ROOT / 'SimpleGame/GameFont.cpp').read_text()
    assert 'Galmuri11 Regular' in font and 'FR_PRIVATE' in font and 'Malgun Gothic' in font
    assert 'NONANTIALIASED_QUALITY' in font
    assert 'nearest ? GL_NEAREST' in (ROOT / 'SimpleGame/TextureAtlas.cpp').read_text()
    # Independent window-unit/framebuffer/letterbox round trips at different DPI and aspect ratios.
    coordinate_cases = 0
    for ww, wh, fw, fh in ((1280, 720, 1280, 720), (1280, 720, 1920, 1080),
                           (1280, 720, 2560, 1440), (900, 1200, 1800, 2400),
                           (1920, 900, 2880, 1350)):
        scale = min(fw / 1280, fh / 720)
        vw, vh = max(1, int(1280 * scale)), max(1, int(720 * scale))
        vx, top = int((fw - vw) / 2), fh - int((fh - vh) / 2) - vh
        def canvas(x, y):
            px, py = math.floor(x * fw / ww), math.floor(y * fh / wh)
            if px < vx or py < top or px >= vx + vw or py >= top + vh:
                return None
            return (px - vx) * 1280 / vw, (py - top) * 720 / vh
        for expected in ((1, 1), (640, 360), (1278, 718), (388, 640), (590, 214)):
            x = (vx + expected[0] * vw / 1280 + .01) * ww / fw
            y = (top + expected[1] * vh / 720 + .01) * wh / fh
            actual = canvas(x, y)
            assert actual is not None and math.dist(actual, expected) < 2
            coordinate_cases += 1
        assert canvas(-1, -1) is None
        assert canvas(ww + 1, wh + 1) is None
    presets = json.loads((ROOT / 'CMakePresets.json').read_text())
    assert len(presets['configurePresets']) == 2 and len(presets['buildPresets']) == 4
    print(json.dumps({'result': 'passed', 'upstream_files_verified': count,
                      'native_dependency_sources': len(required), 'game_sources': len(sources),
                      'coordinate_cases': coordinate_cases, 'native_configurations': 4,
                      'scope': 'source/build graph and independent coordinates; NOT a build or performance test',
                      'not_run': ['C/C++ build/link', 'optional C++ key tests', 'GLFW window/driver',
                                  'actual keyboard/mouse/focus', 'font/screens', 'FPS/CPU/GPU comparison']}, indent=2))


if __name__ == '__main__':
    main()
