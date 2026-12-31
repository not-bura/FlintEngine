#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Text.h"

#include "Domain/Type.h"
#include <array>
#include <filesystem>
#include <map>
#include <vector>

namespace FlintEngine::Editor
{
    struct PackageStore
    {
        using File = std::filesystem::path;
        using Versions = FlintStd::map<UTF8String, UTF8String>;
        struct Package
        {
            File source;
            UTF8String id, title, version, author, description;
            Versions dependencies;
            FlintEngine::Array<ui4, 3> number = decltype(number)::Filled(0);
            bool legacy = false;
            bool local = false;
        };

        File root, registry, bundled;
        FlintEngine::List<Package> catalog;
        Versions direct, resolved;
        UTF8String warning;
        bool blocked = false;

        void Load();
        Package Import(const File& source);
        void Change(const Package& package, bool remove);
        const Package* Find(const UTF8String& id, const UTF8String& version = {}) const;
        static UTF8String Read(const File& file);
    };
}
