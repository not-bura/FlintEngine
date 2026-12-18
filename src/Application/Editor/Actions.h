#pragma once
#include "Domain/Type.h"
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
        std::string_view operation;
        std::string_view builtin{};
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
        { Action::CloseProject, ActionKind::Window, "CloseProject" },
        { Action::Reload, ActionKind::Window, "Reload", "reload" },
        { Action::Exit, ActionKind::Window, "Exit", "exit" },
        { Action::UICheck, ActionKind::Query, "UICheck", "ui-check" },
        { Action::UITree, ActionKind::Query, "UITree" },
        { Action::CreateObject, ActionKind::Edit, "CreateObject" },
        { Action::CreateChild, ActionKind::Edit, "CreateChild" },
        { Action::DuplicateObject, ActionKind::Edit, "DuplicateObject" },
        { Action::DeleteObject, ActionKind::Edit, "DeleteObject" },
        { Action::SceneCheck, ActionKind::Query, "SceneCheck", "scene-check" }
    };

    static_assert(std::size(Actions) == static_cast<size>(Action::Count));
    static_assert([]()
    {
        for (size i = 0; i < std::size(Actions); ++i)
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
    bool ApplyEdit(SceneSession& session, Action action);
}
