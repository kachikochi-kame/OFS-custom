#include "OFS_LuaScriptAPI.h"
#include "OpenFunscripter.h"
#include "UI/OFS_PatternPreview3D.h"

#include <algorithm>
#include <numeric>
#include <limits>

OFS_ScriptAPI::OFS_ScriptAPI(sol::usertype<class OFS_ExtensionAPI>& ofs) noexcept
{
    auto L = sol::state_view(ofs.lua_state());
    auto script = L.new_usertype<LuaFunscript>("Funscript");
    script["hasSelection"] = &LuaFunscript::HasSelection;
    script["actions"] = sol::readonly_property(&LuaFunscript::Actions);
    script["commit"] = &LuaFunscript::Commit;
    script["sort"] = &LuaFunscript::Sort;
    script["closestAction"] = &LuaFunscript::ClosestAction;
    script["closestActionAfter"] = &LuaFunscript::ClosestActionAfter;
    script["closestActionBefore"] = &LuaFunscript::ClosestActionBefore;
    script["selectedIndices"] = &LuaFunscript::SelectedIndices;
    script["markForRemoval"] = &LuaFunscript::MarkForRemoval;
    script["removeMarked"] = &LuaFunscript::RemoveMarked;
    
    script["path"] = sol::readonly_property(&LuaFunscript::Path);
    script["name"] = sol::readonly_property(&LuaFunscript::Name);

    auto action = L.new_usertype<LuaFunscriptAction>("Action",
        sol::constructors<LuaFunscriptAction(lua_Number, lua_Integer), LuaFunscriptAction(lua_Number, lua_Integer, bool)>());
    action["at"] = sol::property(&LuaFunscriptAction::at, &LuaFunscriptAction::set_at);
    action["pos"] = sol::property(&LuaFunscriptAction::pos, &LuaFunscriptAction::set_pos);
    action["selected"] = &LuaFunscriptAction::selected;

    ofs["ActiveIdx"] = OFS_ScriptAPI::ActiveIdx;
    ofs["Script"] = OFS_ScriptAPI::Script;
    ofs["Clipboard"] = OFS_ScriptAPI::Clipboard;
    ofs["Undo"] = OFS_ScriptAPI::Undo;
    ofs["CommitMultiple"] = OFS_ScriptAPI::CommitMultiple;
    ofs["SetPatternPreview"] = OFS_ScriptAPI::SetPatternPreview;
}

lua_Integer OFS_ScriptAPI::ActiveIdx() noexcept
{
    auto app = OpenFunscripter::ptr;
    return app->LoadedProject->ActiveIdx() + 1;
}

std::unique_ptr<LuaFunscript> OFS_ScriptAPI::Script(lua_Integer idx) noexcept
{
    auto app = OpenFunscripter::ptr;
    idx -= 1;
    if(idx < 0 || idx >= app->LoadedFunscripts().size()) {
        return nullptr;
    }
    return std::make_unique<LuaFunscript>(static_cast<int32_t>(idx), app->LoadedFunscripts()[idx]);
}

std::unique_ptr<LuaFunscript> OFS_ScriptAPI::Clipboard() noexcept
{
    auto app = OpenFunscripter::ptr;
    auto clipboard = app->FunscriptClipboard();
    return std::make_unique<LuaFunscript>(clipboard);
}

bool OFS_ScriptAPI::Undo() noexcept
{
    bool undo = false;
    auto app = OpenFunscripter::ptr;
    if(app->undoSystem->MatchUndoTop(StateType::CUSTOM_LUA)) {
        undo = app->undoSystem->Undo();
    }
    return undo;
}

void OFS_ScriptAPI::CommitMultiple(sol::table scriptTable, sol::this_state L) noexcept
{
    FUN_ASSERT(Util::InMainThread(), "Not in main thread.");
    auto app = OpenFunscripter::ptr;

    std::vector<LuaFunscript*> luaScripts;
    UndoContextScripts weakScripts;

    for(auto& [key, val] : scriptTable) {
        if(val.is<LuaFunscript*>()) {
            auto* luaScript = val.as<LuaFunscript*>();
            if(luaScript->GetScript().lock()) {
                luaScripts.push_back(luaScript);
                weakScripts.push_back(luaScript->GetScript());
            }
        }
    }

    if(luaScripts.empty()) return;

    // Single snapshot covers all scripts — one Ctrl+Z undoes all at once
    app->undoSystem->Snapshot(StateType::CUSTOM_LUA, std::move(weakScripts));

    for(auto* luaScript : luaScripts) {
        luaScript->ApplyActions(L);
    }
}

void OFS_ScriptAPI::SetPatternPreview(sol::table data, sol::this_state L) noexcept
{
    auto* preview = OFS_PatternPreview3D::ptr;
    if (!preview) return;

    PatternAxisData axes[6];
    float duration = 0.0f;

    auto typeToAxis = [](const std::string& type) -> int {
        if (type == "roll")  return 0; // AxisRoll
        if (type == "pitch") return 1; // AxisPitch
        if (type == "twist") return 2; // AxisTwist
        if (type == "sway")  return 3; // AxisSway
        if (type == "surge") return 4; // AxisSurge
        return 5; // AxisMain (funscript)
    };

    for (auto& [key, val] : data) {
        if (!val.is<sol::table>()) continue;
        sol::table entry = val.as<sol::table>();

        std::string type = entry.get_or<std::string>("type", "funscript");
        int axisIdx = typeToAxis(type);

        sol::optional<sol::table> actionsOpt = entry.get<sol::optional<sol::table>>("actions");
        if (!actionsOpt) continue;

        auto& axisData = axes[axisIdx];
        for (auto& [ak, av] : *actionsOpt) {
            if (!av.is<sol::table>()) continue;
            sol::table action = av.as<sol::table>();
            sol::optional<lua_Number> atOpt  = action["at"];
            sol::optional<lua_Number> posOpt = action["pos"];
            float at  = atOpt  ? (float)*atOpt  : 0.0f;
            float pos = posOpt ? (float)*posOpt / 100.0f : 0.5f;
            axisData.times.push_back(at);
            axisData.positions.push_back(pos);
        }

        // sort by time
        if (!axisData.times.empty()) {
            std::vector<size_t> idx(axisData.times.size());
            std::iota(idx.begin(), idx.end(), 0);
            std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) {
                return axisData.times[a] < axisData.times[b];
            });
            std::vector<float> st, sp;
            st.reserve(idx.size()); sp.reserve(idx.size());
            for (size_t i : idx) {
                st.push_back(axisData.times[i]);
                sp.push_back(axisData.positions[i]);
            }
            axisData.times = std::move(st);
            axisData.positions = std::move(sp);
        }
    }

    // 全軸のうち最も小さいatを0に正規化してアニメーションを即座に開始させる
    // durationは全軸の末尾時刻の最大値を使う（軸ごとの終端の僅かなズレでループが
    // 短い軸に引きずられて縮むと、短いパターンほど相対的に顕著な早送りに見えるため）
    float minTime = std::numeric_limits<float>::max();
    float maxTime = 0.0f;
    for (int i = 0; i < 6; i++) {
        if (!axes[i].times.empty()) {
            minTime = std::min(minTime, axes[i].times.front());
            maxTime = std::max(maxTime, axes[i].times.back());
        }
    }
    if (minTime == std::numeric_limits<float>::max()) minTime = 0.0f;
    if (minTime > 0.0f) {
        for (int i = 0; i < 6; i++) {
            for (auto& t : axes[i].times) t -= minTime;
        }
    }
    duration = maxTime - minTime;

    preview->SetData(axes, duration);
}

LuaFunscript::LuaFunscript(int32_t scriptIdx, std::weak_ptr<Funscript> script) noexcept
    : script(script), scriptIdx(scriptIdx)
{
    FUN_ASSERT(Util::InMainThread(), "Not in main thread.");
    this->TakeSnapshot();
}

LuaFunscript::LuaFunscript(const FunscriptArray& actions) noexcept
{
    for(auto a : actions) {
        this->actions.emplace_back(a, false);
    }
}

bool LuaFunscript::ApplyActions(sol::this_state L) noexcept
{
    auto ref = script.lock();
    if(!ref) return false;
    FunscriptArray commit;
    FunscriptArray selection;
    commit.reserve(actions.size());
    for(auto action : actions) {
        auto succ = commit.emplace(action.o);
        if(!succ) {
            luaL_error(L.lua_state(), "Tried adding multiple actions with the same timestamp.");
            return false;
        }
        if(action.selected) {
            selection.emplace(action.o);
        }
    }
    ref->SetActions(commit);
    ref->SetSelection(selection);
    return true;
}

void LuaFunscript::Commit(sol::this_state L) noexcept
{
    FUN_ASSERT(Util::InMainThread(), "Not in main thread.");
    auto app = OpenFunscripter::ptr;
    if(script.lock()) {
        app->undoSystem->Snapshot(StateType::CUSTOM_LUA, script);
        ApplyActions(L);
    }
}

std::string LuaFunscript::Path() const noexcept
{
    auto app = OpenFunscripter::ptr;
    auto ptr = script.lock();
    if(scriptIdx > 0 && scriptIdx < app->LoadedFunscripts().size())
    {
        // This is a safety measure in case the LuaFunscript outlives the actual Funscript
        // in which case this shouldn't be equal.
        if(ptr == app->LoadedFunscripts()[scriptIdx])
        {
            auto relPath = app->LoadedFunscripts()[scriptIdx]->RelativePath();
            return app->LoadedProject->MakePathAbsolute(relPath);
        }
    }
    return {};
}

const char* LuaFunscript::Name() const noexcept
{
    auto ref = script.lock();
    if(ref) {
        return ref->Title().c_str();
    }
    return nullptr;
}

bool LuaFunscript::HasSelection() const noexcept
{
    return std::any_of(actions.begin(), actions.end(), [](auto a) { return a.selected; });
}

sol::optional<std::tuple<LuaFunscriptAction, lua_Integer>> LuaFunscript::ClosestAction(lua_Number time) noexcept
{
    float closestDelta = std::numeric_limits<float>::max();
    int closestIdx = -1;
    LuaFunscriptAction closestAction(FunscriptAction(0, 0), false);

    for(uint32_t i=0, size=actions.size(); i < size; i += 1) {
        auto a = actions[i];
        float delta = std::abs(a.at() - time);
        if(delta < closestDelta) {
            closestDelta = delta;
            closestIdx = i;
            closestAction = a;
        }
    }
    if(closestDelta != std::numeric_limits<float>::max()) {
        return sol::make_optional(std::make_tuple(closestAction, closestIdx + 1));
    }
    return sol::optional<std::tuple<LuaFunscriptAction, lua_Integer>>();
}

sol::optional<std::tuple<LuaFunscriptAction, lua_Integer>> LuaFunscript::ClosestActionAfter(lua_Number time) noexcept
{
    float closestDelta = std::numeric_limits<float>::max();
    int closestIdx = -1;
    LuaFunscriptAction closestAction(FunscriptAction(0, 0), false);

    for(uint32_t i=0, size=actions.size(); i < size; i += 1) {
        auto a = actions[i];
        if(a.at() < time) continue;
        float delta = std::abs(a.at() - time);
        if(delta < closestDelta && delta != 0.f) {
            closestDelta = delta;
            closestIdx = i;
            closestAction = a;
        }
    }
    if(closestDelta != std::numeric_limits<float>::max()) {
        return sol::make_optional(std::make_tuple(closestAction, closestIdx + 1));
    }
    return sol::optional<std::tuple<LuaFunscriptAction, lua_Integer>>();
}

sol::optional<std::tuple<LuaFunscriptAction, lua_Integer>> LuaFunscript::ClosestActionBefore(lua_Number time) noexcept
{
    float closestDelta = std::numeric_limits<float>::max();
    int closestIdx = -1;
    LuaFunscriptAction closestAction(FunscriptAction(0, 0), false);

    for(uint32_t i=0, size=actions.size(); i < size; i += 1) {
        auto a = actions[i];
        if(a.at() > time) continue;
        float delta = std::abs(a.at() - time);
        if(delta < closestDelta && delta != 0.f) {
            closestDelta = delta;
            closestIdx = i;
            closestAction = a;
        }
    }
    if(closestDelta != std::numeric_limits<float>::max()) {
        return sol::make_optional(std::make_tuple(closestAction, closestIdx + 1));
    }
    return sol::optional<std::tuple<LuaFunscriptAction, lua_Integer>>();
}

std::vector<lua_Integer> LuaFunscript::SelectedIndices() const noexcept
{
    std::vector<lua_Integer> selectedIndices;
    for(uint32_t i=0, size=actions.size(); i < size; i += 1) {
        if(actions[i].selected) {
            selectedIndices.emplace_back(i+1);
        }
    }
    return selectedIndices;
}

void LuaFunscript::MarkForRemoval(lua_Integer idx, sol::this_state L) noexcept
{
    idx -= 1;
    if(idx >= 0 && idx < actions.size()) {
        markedIndices.insert(idx);
    }
    else {
        luaL_error(L.lua_state(), "Out of bounds index.");
    }
}

lua_Integer LuaFunscript::RemoveMarked() noexcept
{
    LuaFunscriptArray filteredActions;
    for(uint32_t i=0, size=actions.size(); i < size; i += 1) {
        if(markedIndices.find(i) == markedIndices.end()) {
            filteredActions.emplace_back(actions[i]);
        }
    }
    auto removedCount = actions.size() - filteredActions.size();
    actions = std::move(filteredActions);
    markedIndices.clear();
    return removedCount;
}