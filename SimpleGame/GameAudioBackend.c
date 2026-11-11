// stb_vorbis declarations must precede miniaudio's implementation.
#define STB_VORBIS_HEADER_ONLY
#include "Dependencies/miniaudio/extras/stb_vorbis.c"
#undef STB_VORBIS_HEADER_ONLY
#define MINIAUDIO_IMPLEMENTATION
#include "GameAudioBackend.h"
#include "Dependencies/miniaudio/extras/stb_vorbis.c"
