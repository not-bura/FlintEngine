#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Scene/SceneObject.h"
#include "Domain/Std/Memory.h"
#include <string>
#include <vector>

namespace FlintEngine::Runtime
{
    struct SceneData;

    struct WorldProperty
    {
        std::string key;
        std::string literal;
    };

    struct WorldBlock
    {
        std::string type;
        std::string name;
        std::vector<WorldProperty> properties;
        std::vector<WorldBlock> children;

        const std::string* Find(const std::string& key) const;
        std::string Text(const std::string& key) const;
        WorldBlock WithOverrides(const WorldBlock& local) const;
        void Set(const std::string& key, std::string literal);
    };

    struct WorldDocument
    {
        // NOTE: Root blocks are WorldComponents. Entity templates preserve unregistered fields.
        WorldBlock root;
        std::vector<WorldBlock> entities;
        const WorldBlock* Component(const std::string& type, const std::string& name = {}) const;
        static WorldBlock Parse(const UTF8Text& text);
        static SceneData Read(const UTF8Text& text, FlintStd::shared_ptr<const WorldDocument>* world);
        UTF8Text Write(Span<const SceneObject> objects) const;
    };
}
