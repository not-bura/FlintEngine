#pragma once
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Text.h"

#include "CustomProperty.h"
#include "Domain/Type.h"
#include "Domain/UTF8/UTF8Text.h"
#include <span>
#include <iterator>
#include <string_view>

namespace FlintEngine::Editor
{
    enum class Action
    {
        None,
        Undo,
        Redo,
        ResetTransform,
        EditShortcuts,
        WindowList,
        WindowAdd,
        WindowDelete,
        ShowPanel,
        ResetLayout,
        NewProject,
        OpenProject,
        SaveProject,
        SaveAs,
        BuildProject,
        CloseProject,
        Reload,
        Exit,
        UICheck,
        UITree,
        CreateObject,
        CreateChild,
        DuplicateObject,
        DeleteObject,
        SceneCheck,
        SceneInspect,
        SelectEntity,
        AddComponent,
        RemoveComponent,
        SetPosition,
        SetRotation,
        SetScale,
        SetProperty,
        Count
    };

    enum class ActionKind
    {
        Window,
        Query,
        Edit
    };

    struct ActionInfo
    {
        Action action;
        ActionKind kind;
        FlintStd::string_view operation;
        FlintStd::string_view builtin{};
        ui4 arguments = 0;
    };

    // NOTE: Empty operation names are reserved for contextual actions.
    inline constexpr ActionInfo Actions[]{
        { Action::None, ActionKind::Window, "" },
        { Action::Undo, ActionKind::Edit, "Undo", "undo" },
        { Action::Redo, ActionKind::Edit, "Redo", "redo" },
        { Action::ResetTransform, ActionKind::Edit, "ResetTransform" },
        { Action::EditShortcuts, ActionKind::Window, "EditShortcuts" },
        { Action::WindowList, ActionKind::Window, "WindowList" },
        { Action::WindowAdd, ActionKind::Window, "WindowAdd" },
        { Action::WindowDelete, ActionKind::Window, "WindowDelete" },
        { Action::ShowPanel, ActionKind::Window, "" },
        { Action::ResetLayout, ActionKind::Window, "ResetLayout" },
        { Action::NewProject, ActionKind::Window, "NewProject", "new-project" },
        { Action::OpenProject, ActionKind::Window, "OpenProject", "open-project" },
        { Action::SaveProject, ActionKind::Window, "SaveProject", "save-project" },
        { Action::SaveAs, ActionKind::Window, "SaveAs" },
        { Action::BuildProject, ActionKind::Window, "BuildProject", "build-project" },
        { Action::CloseProject, ActionKind::Window, "CloseProject" },
        { Action::Reload, ActionKind::Window, "Reload", "reload" },
        { Action::Exit, ActionKind::Window, "Exit", "exit" },
        { Action::UICheck, ActionKind::Query, "UICheck", "ui-check" },
        { Action::UITree, ActionKind::Query, "UITree" },
        { Action::CreateObject, ActionKind::Edit, "CreateObject" },
        { Action::CreateChild, ActionKind::Edit, "CreateChild" },
        { Action::DuplicateObject, ActionKind::Edit, "DuplicateObject" },
        { Action::DeleteObject, ActionKind::Edit, "DeleteObject" },
        { Action::SceneCheck, ActionKind::Query, "SceneCheck", "scene-check" },
        { Action::SceneInspect, ActionKind::Query, "SceneInspect" },
        { Action::SelectEntity, ActionKind::Edit, "SelectEntity", {}, 1 },
        { Action::AddComponent, ActionKind::Edit, "AddComponent", {}, 1 },
        { Action::RemoveComponent, ActionKind::Edit, "RemoveComponent", {}, 1 },
        { Action::SetPosition, ActionKind::Edit, "SetPosition", {}, 3 },
        { Action::SetRotation, ActionKind::Edit, "SetRotation", {}, 3 },
        { Action::SetScale, ActionKind::Edit, "SetScale", {}, 3 },
        { Action::SetProperty, ActionKind::Edit, "SetProperty", {}, 3 }
    };

    static_assert(FlintStd::size(Actions) == static_cast<size>(Action::Count));
    static_assert([]()
    {
        for (size i = 0; i < FlintStd::size(Actions); ++i)
        {
            if (static_cast<size>(Actions[i].action) != i)
            {
                return false;
            }
        }
        return true;
    }());

    constexpr bool IsQuery(Action action)
    {
        return Actions[static_cast<size>(action)].kind == ActionKind::Query;
    }

    constexpr bool IsEdit(Action action)
    {
        return Actions[static_cast<size>(action)].kind == ActionKind::Edit;
    }

    class SceneSession;
    bool ApplyEdit(SceneSession& session, Action action, FlintStd::span<const UTF8Text> args = {},
                   FlintStd::span<const CustomProperty> fields = {});
}
