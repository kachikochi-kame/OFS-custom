#include "OFS_3DPreview.h"
#include "OFS_Localization.h"
#include "OpenFunscripter.h"
#include "Funscript.h"

#include "imgui.h"

#include <algorithm>
#include <string>

static int detectAxis(const std::string& title) noexcept
{
    std::string low = title;
    std::transform(low.begin(), low.end(), low.begin(), ::tolower);
    if (low.find("roll")  != std::string::npos) return static_cast<int>(OFS_3DPreviewAxisKind::Roll);
    if (low.find("pitch") != std::string::npos) return static_cast<int>(OFS_3DPreviewAxisKind::Pitch);
    if (low.find("twist") != std::string::npos) return static_cast<int>(OFS_3DPreviewAxisKind::Twist);
    if (low.find("sway")  != std::string::npos) return static_cast<int>(OFS_3DPreviewAxisKind::Sway);
    if (low.find("surge") != std::string::npos) return static_cast<int>(OFS_3DPreviewAxisKind::Surge);
    return static_cast<int>(OFS_3DPreviewAxisKind::Main);
}

OFS_3DPreview* OFS_3DPreview::ptr = nullptr;

OFS_3DPreview::OFS_3DPreview() noexcept { ptr = this; }

OFS_3DPreview::~OFS_3DPreview() noexcept
{
    Shutdown();
    if (ptr == this) ptr = nullptr;
}

bool OFS_3DPreview::Init() noexcept
{
    return scene.Init();
}

void OFS_3DPreview::Shutdown() noexcept
{
    scene.Shutdown();
}

void OFS_3DPreview::DrawImGuiWindow(bool* open) noexcept
{
    if (!*open || !scene.IsInitialized()) return;

    ImGui::SetNextWindowSize(ImVec2(300.0f, 420.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(TR_ID(WindowId, Tr::PREVIEW_3D), open)) {
        ImGui::End();
        return;
    }

    // Toolbar row: bounds frame toggle
    ImGui::Checkbox(u8"境界枠", &showBoundsFrame);

    ImVec2 size = ImGui::GetContentRegionAvail();
    int w = (int)size.x;
    int h = (int)size.y;

    if (w >= 1 && h >= 1) {
        // Gather axis values from loaded funscripts
        OFS_3DPreviewPose pose;

        auto* app = OpenFunscripter::ptr;
        if (app && app->LoadedProject && app->LoadedProject->IsValid()) {
            float t = app->player->CurrentTime();
            for (auto& script : app->LoadedFunscripts()) {
                if (!script) continue;
                float n = script->GetPositionAtTime(t) / 100.0f; // 0..1
                auto axis = static_cast<OFS_3DPreviewAxisKind>(detectAxis(script->Title()));
                pose.SetAxis(axis, n);
            }
        }

        uint32_t tex = scene.Render(w, h, pose, showBoundsFrame);
        // Flip UV vertically: OpenGL FBO is bottom-up, ImGui expects top-down
        ImGui::Image((ImTextureID)(intptr_t)tex, size, ImVec2(0, 1), ImVec2(1, 0));
    }

    ImGui::End();
}
