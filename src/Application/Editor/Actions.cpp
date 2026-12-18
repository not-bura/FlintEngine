#include "Actions.h"
#include "SceneSession.h"

namespace FlintEngine::Editor
{
    bool ApplyEdit(SceneSession& session, Action action)
    {
        const auto _cursor = session.Cursor();
        switch (action)
        {
        case Action::Undo:
            session.Undo();
            break;
        case Action::Redo:
            session.Redo();
            break;
        case Action::ResetTransform:
            session.Change({}, SceneSession::Operation::ResetTransform);
            break;
        case Action::CreateObject:
        case Action::CreateChild:
            session.Create(action == Action::CreateChild);
            break;
        case Action::DuplicateObject:
            session.Duplicate();
            break;
        case Action::DeleteObject:
            session.Remove();
            break;
        default:
            return false;
        }
        return session.Cursor() != _cursor;
    }

}
