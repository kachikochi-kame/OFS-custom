#pragma once

#include "OFS_Shader.h"
#include <memory>
#include <cstdint>

// Axis ordering shared by OFS_3DPreview (live funscript position) and
// OFS_PatternPreview3D (Lua pattern data), and mirrored by the axis index
// convention used in OFS_LuaScriptAPI::SetPatternPreview.
enum class OFS_3DPreviewAxisKind : int
{
    Roll = 0,
    Pitch,
    Twist,
    Sway,
    Surge,
    Main,
};

// The 3D transform of the preview model at a single point in time.
// Built up via SetAxis() from normalized (0..1) axis samples.
struct OFS_3DPreviewPose
{
    float mainY = 0.0f;
    float surgeZ = 0.0f;
    float swayX = 0.0f;
    float pitchA = 0.0f;
    float rollA = 0.0f;
    float twistA = 0.0f;

    void SetAxis(OFS_3DPreviewAxisKind kind, float normalized) noexcept;
};

// OpenGL scene (cylinder + twist indicators + bounds frame) shared by
// OFS_3DPreview and OFS_PatternPreview3D so the two windows can never
// visually drift apart from each other. OFS_3DPreview is the reference
// implementation; this is a straight extraction of its rendering code.
class OFS_3DPreviewScene
{
public:
    bool Init() noexcept;
    void Shutdown() noexcept;
    bool IsInitialized() const noexcept { return glInitialized; }

    // Renders into an internally owned FBO (resized as needed) and returns
    // the color texture. All touched GL state is restored before returning.
    uint32_t Render(int width, int height, const OFS_3DPreviewPose& pose, bool showBoundsFrame) noexcept;

    // Size of the currently allocated FBO (0 before the first Render() call).
    int Width() const noexcept { return fbWidth; }
    int Height() const noexcept { return fbHeight; }

private:
    bool glInitialized = false;

    uint32_t fbo = 0;
    uint32_t colorTex = 0;
    uint32_t depthRbo = 0;
    int fbWidth = 0;
    int fbHeight = 0;

    uint32_t cylVao = 0;
    uint32_t cylVbo = 0;
    int cylVertCount = 0;

    uint32_t boxVao = 0;
    uint32_t boxVbo = 0;
    int boxVertCount = 0;

    uint32_t frameVao = 0;
    uint32_t frameVbo = 0;
    uint32_t flatProg = 0;

    std::unique_ptr<LightingShader> shader;

    void ensureFBO(int width, int height) noexcept;
    void buildCylinder() noexcept;
    void buildBox() noexcept;
    void buildBoundsFrame() noexcept;
};
