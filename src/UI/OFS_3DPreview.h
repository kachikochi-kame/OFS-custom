#pragma once

#include "OFS_3DPreviewScene.h"

class OFS_3DPreview {
public:
    static OFS_3DPreview* ptr;
    static constexpr const char* WindowId = "###3DPREVIEW";

    OFS_3DPreview() noexcept;
    ~OFS_3DPreview() noexcept;

    bool Init() noexcept;
    void Shutdown() noexcept;
    void DrawImGuiWindow(bool* open) noexcept;

private:
    bool showBoundsFrame = true;
    OFS_3DPreviewScene scene;
};
