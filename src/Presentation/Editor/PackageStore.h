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
        using File = FlintStd::filesystem::path;
        using Versions = FlintStd::map<FlintStd::string, FlintStd::string>;
        struct Package
        {
            File source;
            FlintStd::string id, title, version, author, description;
            Versions dependencies;
            FlintEngine::Array<ui4, 3> number{};
            bool legacy = false;
            bool local = false;
        };

        File root, registry, bundled;
        FlintEngine::List<Package> catalog;
        Versions direct, resolved;
        FlintStd::string warning;
        bool blocked = false;

        void Load();
        Package Import(const File& source);
        void Change(const Package& package, bool remove);
        const Package* Find(const FlintStd::string& id, const FlintStd::string& version = {}) const;
        static FlintStd::string Read(const File& file);
    };
}
