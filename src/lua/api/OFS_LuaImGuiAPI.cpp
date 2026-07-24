#include "OFS_LuaImGuiAPI.h"
#include "OFS_DynamicFontAtlas.h"
#include "imgui.h"
#include "imgui_stdlib.h"

#include <vector>

namespace {
    // One colored run of text within a single ofs.ComboColored item.
    struct ComboColoredSegment {
        std::string Text;
        bool HasColor = false;
        ImVec4 Color{};
    };

    std::vector<ComboColoredSegment> ParseComboColoredItem(sol::table itemTable) noexcept
    {
        std::vector<ComboColoredSegment> segments;
        int size = itemTable.size();
        segments.reserve(size);
        for (int i = 1; i <= size; i += 1) {
            sol::optional<sol::table> segTable = itemTable[i];
            if (!segTable) continue;

            ComboColoredSegment seg;
            sol::optional<std::string> text = (*segTable)["text"];
            seg.Text = text.value_or("");

            sol::optional<sol::table> color = (*segTable)["color"];
            if (color) {
                seg.HasColor = true;
                seg.Color.x = (*color).get_or("r", 1.0f);
                seg.Color.y = (*color).get_or("g", 1.0f);
                seg.Color.z = (*color).get_or("b", 1.0f);
                seg.Color.w = (*color).get_or("a", 1.0f);
            }
            segments.emplace_back(std::move(seg));
        }
        return segments;
    }

    // Draws colored text segments back to back onto drawList, starting at rect.Min, clipped to rect.
    // Bypasses ImGui's cursor/layout system entirely so it can be safely overlaid on top of an
    // already laid out widget (a Selectable, or the closed ofs.ComboColored preview box) regardless
    // of which window is currently "active" (relevant because opening a combo popup switches the
    // active window mid-call).
    void DrawComboColoredSegments(ImDrawList* drawList, const std::vector<ComboColoredSegment>& segments, ImVec2 clipMin, ImVec2 clipMax) noexcept
    {
        drawList->PushClipRect(clipMin, clipMax, true);
        ImVec2 pos = clipMin;
        ImU32 defaultColor = ImGui::GetColorU32(ImGuiCol_Text);
        for (auto& seg : segments) {
            OFS_DynFontAtlas::AddText(seg.Text);
            ImU32 col = seg.HasColor ? ImGui::ColorConvertFloat4ToU32(seg.Color) : defaultColor;
            drawList->AddText(pos, col, seg.Text.c_str());
            pos.x += ImGui::CalcTextSize(seg.Text.c_str()).x;
        }
        drawList->PopClipRect();
    }
}

OFS_ImGuiAPI::OFS_ImGuiAPI(sol::usertype<class OFS_ExtensionAPI>& ofs) noexcept
{
    ofs["Text"] = OFS_ImGuiAPI::Text;
    ofs["Button"] = OFS_ImGuiAPI::Button;
    ofs.set_function("Input",
        sol::overload(
            OFS_ImGuiAPI::InputText,
            OFS_ImGuiAPI::InputNumberWithoutStepSize,
            OFS_ImGuiAPI::InputNumberWithoutFormat,
            OFS_ImGuiAPI::InputNumber
        )
    );
    ofs["SetNextItemWidth"] = OFS_ImGuiAPI::SetNextItemWidth;
    ofs["SetCursorPosX"]   = OFS_ImGuiAPI::SetCursorPosX;
    ofs["GetCursorPosX"]   = OFS_ImGuiAPI::GetCursorPosX;

    ofs.set_function("InputInt", 
        sol::overload(
            OFS_ImGuiAPI::InputInt,
            OFS_ImGuiAPI::InputIntWithoutStepSize
        )
    );

    ofs.set_function("Drag",
        sol::overload(
            OFS_ImGuiAPI::DragNumberWithoutStepSize,
            OFS_ImGuiAPI::DragNumber
        )
    );
    ofs.set_function("DragInt",
        sol::overload(
            OFS_ImGuiAPI::DragIntWithoutStepSize,
            OFS_ImGuiAPI::DragInt
        )
    );

    ofs["Slider"] = OFS_ImGuiAPI::SliderNumber;
    ofs["SliderInt"] = OFS_ImGuiAPI::SliderInt;

    ofs["Checkbox"] = OFS_ImGuiAPI::Checkbox;
    ofs["Combo"] = OFS_ImGuiAPI::Combo;
    ofs["ComboColored"] = OFS_ImGuiAPI::ComboColored;
    ofs["SameLine"] = OFS_ImGuiAPI::SameLine;
    ofs["Separator"] = OFS_ImGuiAPI::Separator;
    ofs["NewLine"] = OFS_ImGuiAPI::NewLine;
    ofs["Tooltip"] = OFS_ImGuiAPI::Tooltip;
    ofs["CollapsingHeader"] = OFS_ImGuiAPI::CollapsingHeader;
    ofs["BeginDisabled"] = [this](bool disabled) noexcept {return this->BeginDisabled(disabled); };
    ofs["EndDisabled"] = [this]() noexcept {return this->EndDisabled(); };
}

OFS_ImGuiAPI::~OFS_ImGuiAPI() noexcept
{

}

bool OFS_ImGuiAPI::Validate() noexcept
{
    // if this returns false the api was used incorrectly
    bool valid = BeginEndDisableCounter == 0;
    if(!valid) ErrorStr = "Wrong use of BeginDisabled/EndDisabled";
	if(!valid) TrySafe(); // try prevent crash
    return valid;
}

void OFS_ImGuiAPI::TrySafe() noexcept
{
    // try to safe ofs from crashing due to wrong api use
    while(this->BeginEndDisableCounter > 0) {
        ImGui::EndDisabled();
        this->BeginEndDisableCounter -= 1;
    }
}

void OFS_ImGuiAPI::BeginDisabled(bool disable) noexcept
{
    this->BeginEndDisableCounter += 1;
    ImGui::BeginDisabled(disable);
}

void OFS_ImGuiAPI::EndDisabled() noexcept
{
    if(this->BeginEndDisableCounter > 0) {
        this->BeginEndDisableCounter -= 1;
        ImGui::EndDisabled();
    }
}

void OFS_ImGuiAPI::Text(const char* txt) noexcept
{
    OFS_DynFontAtlas::AddText(txt);
    ImGui::TextUnformatted(txt);
}

bool OFS_ImGuiAPI::Button(const char* txt) noexcept
{
    OFS_DynFontAtlas::AddText(txt);
    return ImGui::Button(txt);
}

std::tuple<lua_Number, bool> OFS_ImGuiAPI::DragNumber(const char* txt, lua_Number current, lua_Number stepSize) noexcept
{
    bool valueChanged = ImGui::DragScalar(txt, ImGuiDataType_Double, &current, stepSize);
    return std::make_tuple(current, valueChanged);
}

std::tuple<lua_Integer, bool> OFS_ImGuiAPI::DragInt(const char* txt, lua_Integer current, lua_Integer stepSize) noexcept
{
    bool valueChanged = ImGui::DragScalar(txt, ImGuiDataType_S64, &current, stepSize);
    return std::make_tuple(current, valueChanged);
}

std::tuple<std::string, bool> OFS_ImGuiAPI::InputText(const char* txt, std::string current) noexcept
{
    bool valueChanged = ImGui::InputText(txt, &current);
    return std::make_tuple(current, valueChanged);
}

std::tuple<lua_Integer, bool> OFS_ImGuiAPI::InputInt(const char* txt, lua_Integer current, lua_Integer stepSize) noexcept
{
    bool valueChanged = ImGui::InputScalar(txt, ImGuiDataType_S64, &current, &stepSize);
    return std::make_tuple(current, valueChanged);
}

std::tuple<lua_Number, bool> OFS_ImGuiAPI::InputNumber(const char* txt, lua_Number current, lua_Number stepSize, const char* format) noexcept
{
    bool valueChanged = ImGui::InputDouble(txt, &current, stepSize, 0.0, format);
    return std::make_tuple(current, valueChanged);
}

void OFS_ImGuiAPI::SetNextItemWidth(lua_Number width) noexcept
{
    ImGui::SetNextItemWidth((float)width);
}

void OFS_ImGuiAPI::SetCursorPosX(lua_Number x) noexcept
{
    ImGui::SetCursorPosX((float)x);
}

lua_Number OFS_ImGuiAPI::GetCursorPosX() noexcept
{
    return (lua_Number)ImGui::GetCursorPosX();
}

std::tuple<lua_Number, bool> OFS_ImGuiAPI::SliderNumber(const char* txt, lua_Number current, lua_Number min, lua_Number max) noexcept
{
    bool valueChanged = ImGui::SliderScalar(txt, ImGuiDataType_Double, &current, &min, &max);
    return std::make_tuple(current, valueChanged);
}

std::tuple<lua_Integer, bool> OFS_ImGuiAPI::SliderInt(const char* txt, lua_Integer current, lua_Integer min, lua_Integer max) noexcept
{
    bool valueChanged = ImGui::SliderScalar(txt, ImGuiDataType_S64, &current, &min, &max);
    return std::make_tuple(current, valueChanged);
}

std::tuple<bool, bool> OFS_ImGuiAPI::Checkbox(const char* txt, bool current) noexcept
{
    OFS_DynFontAtlas::AddText(txt);
    bool valueChanged = ImGui::Checkbox(txt, &current);
    return std::make_tuple(current, valueChanged);
}

std::tuple<lua_Integer, bool> OFS_ImGuiAPI::Combo(const char* txt, lua_Integer currentSelection, sol::table items) noexcept
{
    OFS_DynFontAtlas::AddText(txt);
    bool valueChanged = false;
    sol::reference currentItem = items.raw_get<sol::reference>(currentSelection);
    auto currentItemStack = sol::stack::push_pop(currentItem);   
    auto currentItemStr = lua_tostring(items.lua_state(), currentItemStack.m_index);

    if(currentItemStr) {
        OFS_DynFontAtlas::AddText(currentItemStr);
        if(ImGui::BeginCombo(txt, currentItemStr)) {
            for(int i=1, size=items.size(); i <= size; i += 1) {
                sol::reference item = items[i];
                auto stackItem = sol::stack::push_pop(item);
                auto itemStr = lua_tostring(items.lua_state(), stackItem.m_index);
                if(itemStr) {
                    OFS_DynFontAtlas::AddText(itemStr);
                    if(ImGui::Selectable(itemStr, i == currentSelection)) {
                        currentSelection = i;
                        valueChanged = true;
                    }
                }
            }
            ImGui::EndCombo();
        }
    }
    else {
        luaL_error(items.lua_state(), "Something went wrong in ofs.Combo");
    }
    return std::make_tuple(currentSelection, valueChanged);
}

std::tuple<lua_Integer, bool> OFS_ImGuiAPI::ComboColored(const char* txt, lua_Integer currentSelection, sol::table items) noexcept
{
    OFS_DynFontAtlas::AddText(txt);
    bool valueChanged = false;

    sol::optional<sol::table> currentItem = items[currentSelection];
    if (!currentItem) {
        luaL_error(items.lua_state(), "Something went wrong in ofs.ComboColored");
        return std::make_tuple(currentSelection, valueChanged);
    }
    auto currentSegments = ParseComboColoredItem(*currentItem);

    // Captured before BeginCombo, because opening the popup makes it (not this window) "current".
    ImDrawList* parentDrawList = ImGui::GetWindowDrawList();

    bool comboOpen = ImGui::BeginCombo(txt, "");
    {
        ImVec2 comboMin = ImGui::GetItemRectMin();
        ImVec2 comboMax = ImGui::GetItemRectMax();
        auto& style = ImGui::GetStyle();
        float arrowWidth = ImGui::GetFrameHeight();
        ImVec2 textMin(comboMin.x + style.FramePadding.x, comboMin.y + style.FramePadding.y);
        ImVec2 textMax(comboMax.x - arrowWidth, comboMax.y - style.FramePadding.y);
        DrawComboColoredSegments(parentDrawList, currentSegments, textMin, textMax);
    }

    if (comboOpen) {
        for (int i = 1, size = items.size(); i <= size; i += 1) {
            sol::optional<sol::table> itemTable = items[i];
            if (!itemTable) continue;
            auto segments = ParseComboColoredItem(*itemTable);

            ImGui::PushID(i);
            bool isSelected = (i == currentSelection);
            bool clicked = ImGui::Selectable("##OFS_ComboColoredItem", isSelected);
            DrawComboColoredSegments(ImGui::GetWindowDrawList(), segments, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
            ImGui::PopID();

            if (clicked) {
                currentSelection = i;
                valueChanged = true;
            }
        }
        ImGui::EndCombo();
    }

    return std::make_tuple(currentSelection, valueChanged);
}

void OFS_ImGuiAPI::SameLine() noexcept
{
    ImGui::SameLine();
}

void OFS_ImGuiAPI::NewLine() noexcept
{
    ImGui::NewLine();
}

void OFS_ImGuiAPI::Separator() noexcept
{
    ImGui::Separator();
}

void OFS_ImGuiAPI::Tooltip(const char* txt) noexcept
{
    if(ImGui::IsItemHovered()) {
        OFS_DynFontAtlas::AddText(txt);
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(txt);
        ImGui::EndTooltip();
    }
}

bool OFS_ImGuiAPI::CollapsingHeader(const char* txt) noexcept
{
    OFS_DynFontAtlas::AddText(txt);
    return ImGui::CollapsingHeader(txt, ImGuiTreeNodeFlags_None);
}