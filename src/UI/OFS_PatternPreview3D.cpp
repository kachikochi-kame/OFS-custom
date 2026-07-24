#include "OFS_PatternPreview3D.h"
#include "OFS_Localization.h"

#include "imgui.h"

#include <cmath>
#include <algorithm>

OFS_PatternPreview3D* OFS_PatternPreview3D::ptr = nullptr;

OFS_PatternPreview3D::OFS_PatternPreview3D() noexcept { ptr = this; }

OFS_PatternPreview3D::~OFS_PatternPreview3D() noexcept
{
    Shutdown();
    if (ptr == this) ptr = nullptr;
}

bool OFS_PatternPreview3D::Init() noexcept
{
    return scene.Init();
}

void OFS_PatternPreview3D::Shutdown() noexcept
{
    scene.Shutdown();
}

void OFS_PatternPreview3D::SetData(PatternAxisData newAxes[6], float newDuration) noexcept
{
    for (int i = 0; i < 6; i++) {
        axes[i] = std::move(newAxes[i]);
    }
    duration = newDuration > 0.0f ? newDuration : 1.0f;
    loopTime = 0.0f;
    hasData = true;
    wantShow = true;
}

float OFS_PatternPreview3D::getAxisValue(OFS_3DPreviewAxisKind axis, float t) const noexcept
{
    const auto& ax = axes[static_cast<int>(axis)];
    if (ax.times.empty()) return 0.5f;

    auto sample = [&](float st) -> float {
        auto it = std::lower_bound(ax.times.begin(), ax.times.end(), st);
        if (it == ax.times.begin()) return ax.positions[0];
        if (it == ax.times.end())   return ax.positions.back();
        size_t idx = (size_t)std::distance(ax.times.begin(), it);
        float t1 = ax.times[idx - 1], t2 = ax.times[idx];
        float p1 = ax.positions[idx - 1], p2 = ax.positions[idx];
        if (t2 == t1) return p2;
        return p1 + (p2 - p1) * ((st - t1) / (t2 - t1));
    };

    // ループ先頭のみ片側ブレンド: t=0 で前ループ末尾の値から自然に遷移
    // これにより位置の飛び（C0 不連続）が解消される
    float blendWindow = std::min(duration * 0.05f, 0.2f);
    if (duration > blendWindow * 2.0f && t < blendWindow) {
        float alpha = t / blendWindow;
        alpha = alpha * alpha * (3.0f - 2.0f * alpha);  // smoothstep
        float endVal = sample(duration);  // ループ末尾の正確な値
        return endVal * (1.0f - alpha) + sample(t) * alpha;
    }

    return sample(t);
}

void OFS_PatternPreview3D::DrawImGuiWindow(bool* open) noexcept
{
    if (!scene.IsInitialized()) return;

    // データがセットされたらウィンドウを自動表示
    if (wantShow) {
        *open = true;
        wantShow = false;
    }

    if (!*open) return;

    if (hasData && duration > 0.0f) {
        float dt = std::min(ImGui::GetIO().DeltaTime, 0.05f);
        loopTime += dt;
        if (loopTime >= duration) loopTime = std::fmod(loopTime, duration);
    }

    ImGui::SetNextWindowSize(ImVec2(300.0f, 420.0f), ImGuiCond_FirstUseEver);
    bool windowVisible = ImGui::Begin(TR_ID(WindowId, Tr::EXTENSION_3D_PREVIEW), open);

    auto buildPose = [this]() noexcept {
        float t = loopTime;
        OFS_3DPreviewPose pose;
        pose.SetAxis(OFS_3DPreviewAxisKind::Main,  getAxisValue(OFS_3DPreviewAxisKind::Main,  t));
        pose.SetAxis(OFS_3DPreviewAxisKind::Surge, getAxisValue(OFS_3DPreviewAxisKind::Surge, t));
        pose.SetAxis(OFS_3DPreviewAxisKind::Sway,  getAxisValue(OFS_3DPreviewAxisKind::Sway,  t));
        pose.SetAxis(OFS_3DPreviewAxisKind::Pitch, getAxisValue(OFS_3DPreviewAxisKind::Pitch, t));
        pose.SetAxis(OFS_3DPreviewAxisKind::Roll,  getAxisValue(OFS_3DPreviewAxisKind::Roll,  t));
        pose.SetAxis(OFS_3DPreviewAxisKind::Twist, getAxisValue(OFS_3DPreviewAxisKind::Twist, t));
        return pose;
    };

    if (!windowVisible) {
        // ウィンドウが非アクティブなタブでも描画を更新し続ける
        if (hasData && scene.Width() >= 1 && scene.Height() >= 1) {
            scene.Render(scene.Width(), scene.Height(), buildPose(), showBoundsFrame);
        }
        ImGui::End();
        return;
    }

    if (!hasData) {
        ImGui::TextUnformatted(TR(PATTERN_PREVIEW_NO_DATA));
        ImGui::TextUnformatted(TR(PATTERN_PREVIEW_HINT));
        ImGui::End();
        return;
    }

    ImGui::Checkbox(TR(PATTERN_PREVIEW_BOUNDS_FRAME), &showBoundsFrame);
    ImGui::SameLine();
    ImGui::Text(TR(PATTERN_PREVIEW_TIME_FMT), loopTime, duration);

    ImVec2 size = ImGui::GetContentRegionAvail();
    int w = (int)size.x;
    int h = (int)size.y;

    if (w >= 1 && h >= 1) {
        uint32_t tex = scene.Render(w, h, buildPose(), showBoundsFrame);
        ImGui::Image((ImTextureID)(intptr_t)tex, size, ImVec2(0, 1), ImVec2(1, 0));
    }

    ImGui::End();
}
