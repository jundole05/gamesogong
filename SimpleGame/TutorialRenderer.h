#pragma once
#include "Dependencies/glew.h"
#include "GameMath.h"
#include "SkinnedRenderer.h"
#include "Actor.h"
#include "CharacterAppearance.h"
#include "TextureAtlas.h"
#include "GameFont.h"
#include "PerformanceProfiler.h"
#include <functional>
#include <array>
#include "ModelCache.h"
#include "FirstLevelAssets.h"
#include <vector>
#include <string>
#include <map>

namespace tutorial
{
    struct Color
    {
        float r, g, b, a;

        Color(unsigned rgb = 0xffffff, float alpha = 1)
            : r(((rgb >> 16) & 255) / 255.f), g(((rgb >> 8) & 255) / 255.f), b((rgb & 255) / 255.f), a(alpha)
        {
        }
    };

    struct WorldTransparentDraw
    {
        float depth;
        std::function<void()> draw;
        bool afterSprites = false;
    };

    // Screen coordinates are top-left based in a letterboxed 1280 x 720 canvas.
    // Geometry and Korean text use the same shader and alpha-blended triangle stream.
    class TutorialRenderer
    {
    public:
        bool Initialize(bool overlayOnly = false);
        void Shutdown();
        void Resize(int width, int height);
        bool PointerToCanvas(int x, int y, Vec2& position) const;

        Vec2 CanvasPerPixel() const
        {
            return {1280.f / viewW, 720.f / viewH};
        }

        void Begin(float time = 0);
        void BeginWorld();
        void FinishWorld(std::vector<skeletal::MeshDraw>& meshes,
                         const skeletal::Mat4& camera,
                         skeletal::Vec3 eye,
                         float brightness,
                         const std::function<void()>& groundPass = {},
                         const std::function<void()>& opaquePass = {},
                         std::vector<WorldTransparentDraw> transparentDraws = {});

        void GroundEffects(bool value)
        {
            groundEffects = value;
        }

        void TransparentEffect(bool value)
        {
            transparentEffect = value;
        }

        bool WorldDepth() const
        {
            return worldDepth;
        }

        void BeginOverlay(); // Draw UI over an existing 3D default-framebuffer image without clearing it.
        void Composite();    // Finish world post-processing before drawing sharp UI.
        void End(std::uint64_t externalBufferBytes = 0, std::uint64_t externalTextureBytes = 0);
        bool IsVisible(Vec2 pivot, Vec2 halfExtent, Vec2 scale, float rotation, Vec2 offset) const;
        void DrawStaticTerrain(const std::vector<Actor>& actors,
                               std::uint64_t contentVersion,
                               Vec2 cameraOffset,
                               const std::function<void()>& build);
        // Same cache, keyed only by contentVersion (callers that draw map cells without per-cell Actors).
        void DrawStaticTerrain(std::uint64_t contentVersion, Vec2 cameraOffset, const std::function<void()>& build);
        void DrainGPUQueries();
        void PushActorTransform(Vec2 pivot, Vec2 scale, float rotation, Vec2 offset);
        void PopActorTransform();
        void Triangle(Vec2 a, Vec2 b, Vec2 c, Color color);
        void Quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color);
        void Rect(float x, float y, float w, float h, Color color);
        void Ellipse(Vec2 p, float rx, float ry, Color color, int segments = 24);
        void Line(Vec2 a, Vec2 b, float width, Color color);
        void SoftEllipse(Vec2 p, float rx, float ry, Color color);
        void MaterialQuad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color, int material, Vec2 origin, Vec2 span);
        void Character(Vec2 feet,
                       unsigned color,
                       int direction,
                       int frame,
                       float alpha = 1,
                       CharacterAppearance appearance = CharacterAppearance::Adventurer,
                       float attackPhase = -1,
                       float flash = 0);
        void PrepareLevelAssets();
        // armor: icon key of the worn armour, empty for the plain clothes.
        void PlayerPortrait(Vec2 centre, float radius, const std::string& armor);
        void Model(ModelKind kind, Vec2 feet, Vec2 scale = Vec2(1, 1), Color tint = Color(), float flash = 0);
        std::wstring CacheSummary() const;
        bool Image(const std::string& name, float x, float y, float w, float h, Color tint = Color());
        Vec2 PrepareImage(const std::string& name);
        bool ImageQuad(const std::string& name,
                       Vec2 source,
                       Vec2 extent,
                       const std::array<Vec2, 4>& corners,
                       Color tint = Color(),
                       bool additive = false);
        bool ImageFit(const std::string& name, float x, float y, float w, float h);
        bool ImageCircle(const std::string& name, Vec2 centre, float radius);
        bool ImageRegion(const std::string& name,
                         Vec2 source,
                         Vec2 extent,
                         Vec2 position,
                         Vec2 size,
                         Color tint = Color());
        bool NineSlice(const std::string& name, float x, float y, float w, float h, float corner);
        // Draws a whole external OpenGL texture (for example a video frame) into a screen rectangle.
        // uv0/uv1 pick the part of the texture to show (default: all of it).
        void TextureQuad(GLuint texture,
                         float x,
                         float y,
                         float w,
                         float h,
                         Color tint = Color(),
                         Vec2 uv0 = {0, 0},
                         Vec2 uv1 = {1, 1});
        bool ItemIcon(const std::string& key, float x, float y, float w, float h);
        void Text(float x,
                  float y,
                  const std::wstring& text,
                  int size = 18,
                  Color color = Color(0xece5d2),
                  bool centred = false);
        Vec2 MeasureText(const std::wstring& text, int size);
        void TextFit(float x,
                     float y,
                     float width,
                     float height,
                     const std::wstring& text,
                     int size = 18,
                     Color color = Color(0xece5d2),
                     bool rightAligned = false);
        void TextBlock(float x,
                       float y,
                       int maxWidth,
                       const std::wstring& text,
                       int size = 18,
                       Color color = Color(0xece5d2),
                       int maxHeight = -1);

    private:
        struct UIImage
        {
            AtlasRegion region;
            int width = 0, height = 0;
        };

        UIImage& LoadUIImage(const std::string& name);
        std::map<std::string, UIImage> uiImages;
        std::map<std::string, std::array<int, 4>> itemCells;
        bool itemCellsLoaded = false;
        GameFont gameFont;
        bool screenText = false;
        std::map<std::pair<int, std::wstring>, Vec2> textMetrics;
        bool overlayOnlyMode = false;
        bool transparentEffect = false;
        bool groundEffects = false;
        bool additiveImage = false;
        bool worldDepth = false;
        GLuint sceneDepth = 0;
        double passSums[4] = {};
        unsigned passSamples = 0;
        void RestoreGeometryState();

        struct ActorTransform
        {
            Vec2 pivot;
            Vec2 scale;
            Vec2 offset;
            float cosine;
            float sine;
        };

        std::vector<ActorTransform> actorTransforms;

        struct Vertex
        {
            float x, y, u, v, r, g, b, a, material, depth = 0;
            bool effect = false;
        };

        struct Label
        {
            AtlasRegion region;
            int width = 0, height = 0;
        };

        struct DrawBatch
        {
            GLuint texture;
            GLint first;
            GLsizei count;
            bool additive = false;
        };

        struct GPUFrame
        {
            GLuint queries[9] = {};
            bool worldDepth = false;
            std::uint64_t frame = 0;
            bool pending = false;
        };

        std::vector<Vertex> vertices;
        std::vector<DrawBatch> renderQueue;
        TextureAtlas spriteAtlas;
        TextureAtlas textAtlas{true};
        AtlasRegion whiteRegion, activeRegion;
        std::size_t streamCapacity = 0;

        struct TerrainRange
        {
            GLint first;
            GLsizei count;
            Vec2 minimum;
            Vec2 maximum;
        };

        std::vector<TerrainRange> terrainRanges;
        std::vector<GLint> visibleTerrainFirst;
        std::vector<GLsizei> visibleTerrainCounts;
        GLuint terrainVbo = 0;
        GLsizei terrainVertexCount = 0;
        std::uint64_t terrainSignature = 0;
        bool terrainValid = false;
        bool capturingTerrain = false;
        Vec2 terrainCaptureOffset;
        std::array<GPUFrame, 8> gpuFrames;
        int gpuSlot = -1;
        int bloomIterations = 2;
        bool bloomEnabled = true;
        std::map<std::pair<int, std::wstring>, Label> labels;
        std::map<std::pair<int, std::wstring>, std::vector<std::wstring>> wrapped;
        GLuint program = 0, vao = 0, vbo = 0, white = 0, active = 0;
        GLuint post = 0, sceneFbo = 0, sceneTexture = 0;
        GLuint bloomFbo[2] = {}, bloomTexture[2] = {};
        std::map<std::uint64_t, AtlasRegion> sprites;
        std::map<ModelKind, AtlasRegion> models;
        AtlasRegion playerPortrait;
        ModelCache modelCache;
        bool composited = false;
        int viewX = 0, viewY = 0, viewW = 1280, viewH = 720;
        int windowHeight = 720;
        void Flush();
        void Texture(const AtlasRegion& region);
        void BindGeometry(GLuint buffer);
        void RecordDraw(GLsizei vertexCount, bool postPass = false, unsigned subcommands = 1);
        const std::vector<Vec2>& Circle(int segments);
        void Push(Vec2 p, Vec2 uv, Color color, float material = 0);
        bool CreatePost();
        AtlasRegion LoadModel(ModelKind kind);
        AtlasRegion LoadPlayerPortrait();
        AtlasRegion LoadCharacter(unsigned color, CharacterAppearance appearance, bool attacking = false);
        std::map<int, std::vector<Vec2>> circles;
        Label MakeLabel(const std::wstring& text, int size);
    };
} // namespace tutorial
