# miniaudio 0.11.26

Official release: https://github.com/mackron/miniaudio/releases/tag/0.11.26
(\`877ea4a\`). Original files from the tag, with LF/CRLF bytes preserved.

- miniaudio.h: 6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e
- miniaudio.c: ab1984bb9804ffd7b0303813595d0b345a8a86c34da1daffc353a14b34102a65
- extras/stb_vorbis.c: 4c7cb2ff1f7011e9d67950446b7eb9ca044f2e464d76bfbb0b84dd2e23e65636
- LICENSE: 457f1b500e0adf6bc059edddfa78a2f62012e7c3bb43476c20e0bd23b25ba0eb

The game compiles the single-header implementation through
\`GameAudioBackend.c\`, with bundled stb_vorbis declared before implementation.
The original miniaudio.c is kept for provenance and is not compiled separately.
stb_vorbis-LICENSE.txt reproduces the license at the end of extras/stb_vorbis.c.
