#pragma once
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
        using Versions = std::map<std::string, std::string>;
        struct Package
        {
            File source;
            std::string id, title, version, author, description;
            Versions dependencies;
            std::array<ui4, 3> number{};
            bool legacy = false;
            bool local = false;
        };

        File root, registry, bundled;
        std::vector<Package> catalog;
        Versions direct, resolved;
        std::string warning;
        bool blocked = false;

        void Load();
        Package Import(const File& source);
        void Change(const Package& package, bool remove);
        const Package* Find(const std::string& id, const std::string& version = {}) const;
        static std::string Read(const File& file);
    };
}
