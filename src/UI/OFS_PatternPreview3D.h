#pragma once

#include "OFS_3DPreviewScene.h"
#include <cstdint>
#include <vector>

struct PatternAxisData {
    std::vector<float> times;
    std::vector<float> positions; // normalized 0..1
};

class OFS_PatternPreview3D {
public:
    static OFS_PatternPreview3D* ptr;
    static constexpr const char* WindowId = "###PATTERN3DPREVIEW";

    OFS_PatternPreview3D() noexcept;
    ~OFS_PatternPreview3D() noexcept;

    bool Init() noexcept;
    void Shutdown() noexcept;
    void DrawImGuiWindow(bool* open) noexcept;

    void SetData(PatternAxisData newAxes[6], float newDuration) noexcept;
    bool WantsShow() noexcept { bool v = wantShow; wantShow = false; return v; }
    bool IsAnimating() const noexcept { return hasData && duration > 0.0f; }

private:
    bool showBoundsFrame = true;
    bool hasData = false;
    bool wantShow = false;

    float loopTime = 0.0f;
    float duration = 1.0f;

    PatternAxisData axes[6];

    OFS_3DPreviewScene scene;

    float getAxisValue(OFS_3DPreviewAxisKind axis, float t) const noexcept;
};
