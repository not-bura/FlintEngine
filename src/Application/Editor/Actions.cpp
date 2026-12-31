#include "Domain/Std/Containers.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Text.h"

#include "ComponentSchema.h"
#include "Actions.h"
#include "SceneSession.h"
#include <charconv>
#include <cmath>
#include <stdexcept>

namespace FlintEngine::Editor
{
    namespace
    {
        sf4 Coordinate(const UTF8Text& text)
        {
            const auto _bytes = text.View();
            sf4 _value{};
            const auto _end = _bytes.data() + _bytes.size();
            const auto _parsed = FlintStd::from_chars(_bytes.data(), _end, _value);
            if (_parsed.ec != FlintStd::errc{} || _parsed.ptr != _end || !FlintStd::isfinite(_value) ||
                FlintStd::abs(_value) > 10000000.f)
            {
                throw FlintStd::invalid_argument("Expected a finite coordinate within +/-10000000");
            }
            return _value;
        }
    }

    bool ApplyEdit(SceneSession& session, Action action, Span<const UTF8Text> args,
                   Span<const CustomProperty> fields)
    {
        if (args.size() != ACTIONS[static_cast<size>(action)].arguments)
        {
            return false;
        }
        const auto _cursor = session.Cursor();
        switch (action)
        {
        case Action::SelectEntity:
            return session.Select(EntityId(args.front()));
        case Action::AddComponent:
        {
            FlintEngine::List<ComponentValue> _defaults;
            for (const auto& field : fields)
            {
                if (field.initial.type == args.front())
                {
                    _defaults.push_back(field.initial);
                }
            }
            return session.SetComponent(args.front(), true, _defaults);
        }
        case Action::RemoveComponent:
            return session.SetComponent(args.front(), false);
        case Action::SetProperty:
        {
            for (const auto& field : fields)
            {
                if (field.initial.type != args[0] || field.initial.key != args[1])
                {
                    continue;
                }
                const auto _text = args[2].View();
                const auto _end = _text.data() + _text.size();
                double _number{};
                const auto _result = FlintStd::from_chars(_text.data(), _end, _number);
                if (_result.ec != FlintStd::errc{} || _result.ptr != _end || FlintStd::abs(_number) > 10000000 ||
                    !field.Accepts(field.kind == "float" ? static_cast<sf4>(_number) : _number))
                {
                    throw FlintStd::invalid_argument("Invalid component value");
                }
                return session.SetValue({ args[0], args[1], static_cast<sf4>(_number) });
            }
            const auto _field = FindTransformField(args[1].View());
            if (args[0] != "Transform" || !_field.group)
            {
                throw FlintStd::invalid_argument("Unknown component property");
            }
            if (!session.HasSelection())
            {
                return false;
            }
            auto _transform = session.Selected().transform;
            (_transform.*_field.group->member).*_field.axis = Coordinate(args[2]);
            session.Change(_transform);
            break;
        }
        case Action::SetPosition:
        case Action::SetRotation:
        case Action::SetScale:
        {
            if (!session.HasSelection())
            {
                return false;
            }
            auto _transform = session.Selected().transform;
            auto& _target = action == Action::SetPosition   ? _transform.position
                            : action == Action::SetRotation ? _transform.rotation
                                                           : _transform.scale;
            _target = { Coordinate(args[0]), Coordinate(args[1]), Coordinate(args[2]) };
            session.Change(_transform);
            break;
        }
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
