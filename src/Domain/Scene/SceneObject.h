#pragma once
#include "Domain/Scene/Transform.h"
#include "Domain/UTF8/UTF8Text.h"
#include <memory>
#include <span>
#include <vector>

namespace FlintEngine
{
    struct EntityId
    {
        UTF8Text value;
        EntityId() = default;
        EntityId(UTF8Text text)
            : value(std::move(text))
        {
        }
        auto operator<=>(const EntityId&) const = default;
        bool operator==(const EntityId&) const = default;
        bool operator==(std::string_view text) const
        {
            return value == text;
        }
        std::string_view View() const& noexcept
        {
            return value.View();
        }
        std::string_view View() const&& = delete;
    };

    struct ComponentValue
    {
        UTF8Text type;
        UTF8Text key;
        sf4 value;
    };

    struct ComponentData
    {
        std::vector<UTF8Text> types;
        std::vector<ComponentValue> values;
    };

    struct SceneObject
    {
        EntityId id;
        UTF8Text name;
        UTF8Text component;
        Transform transform;
        ui4 depth = 0;
        std::shared_ptr<const ComponentData> extra;

        std::span<const ComponentValue> Values() const
        {
            return extra ? std::span<const ComponentValue>(extra->values) : std::span<const ComponentValue>{};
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
                : std::make_shared<const ComponentData>(std::move(data));
        }

        std::span<const UTF8Text> Additional() const
        {
            return extra ? std::span<const UTF8Text>(extra->types) : std::span<const UTF8Text>{};
        }

        void SetAdditional(std::vector<UTF8Text> types)
        {
            const auto _values = Values();
            SetData({ std::move(types), { _values.begin(), _values.end() } });
        }

        bool Has(std::string_view type) const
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
