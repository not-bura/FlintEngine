#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Domain/Scene/Transform.h"
#include "Domain/UTF8/UTF8Text.h"
#include <memory>
#include <vector>

namespace FlintEngine
{
    struct EntityId
    {
        UTF8Text value;
        EntityId() = default;
        EntityId(UTF8Text text)
            : value(FlintStd::move(text))
        {
        }
        auto operator <=> (const EntityId&) const = default;
        bool operator == (const EntityId&) const = default;
        bool operator == (UTF8StringView text) const
        {
            return value == text;
        }
        UTF8StringView View() const& noexcept
        {
            return value.View();
        }
        UTF8StringView View() const&& = delete;
    };

    struct ComponentValue
    {
        UTF8Text type;
        UTF8Text key;
        sf4 value;
    };

    struct ComponentData
    {
        FlintEngine::List<UTF8Text> types;
        FlintEngine::List<ComponentValue> values;
    };

    struct SceneObject
    {
        EntityId id;
        UTF8Text name;
        UTF8Text component;
        Transform transform;
        ui4 depth = 0;
        FlintStd::shared_ptr<const ComponentData> extra;
        // NOTE: Keep source fields through edits, duplication and undo.
        ::size sourceIndex = 0;

        Span<const ComponentValue> Values() const
        {
            return extra ? Span<const ComponentValue>(extra->values) : Span<const ComponentValue>{};
        }

        sf4 Value(const UTF8Text& type, const UTF8Text& key, sf4 fallback) const
        {
            for (const auto& entry : Values())
            {
                if (entry.type == type && entry.key == key)
                {
                    return entry.value;
                }
            }
            return fallback;
        }

        void SetData(ComponentData data)
        {
            extra = data.types.empty() && data.values.empty() ? nullptr
                : FlintStd::make_shared<const ComponentData>(FlintStd::move(data));
        }

        Span<const UTF8Text> Additional() const
        {
            return extra ? Span<const UTF8Text>(extra->types) : Span<const UTF8Text>{};
        }

        void SetAdditional(FlintEngine::List<UTF8Text> types)
        {
            const auto _values = Values();
            SetData({ FlintStd::move(types), { _values.begin(), _values.end() } });
        }

        bool Has(UTF8StringView type) const
        {
            if (type == "Transform" || component == type)
            {
                return true;
            }
            for (const auto& entry : Additional())
            {
                if (entry == type)
                {
                    return true;
                }
            }
            return false;
        }
    };
}
