#pragma once
#include "Application/Editor/ProjectSession.h"

namespace FlintEngine::IO
{
    class ProjectFiles final : public Editor::ProjectStorage
    {
    public:
        UTF8Text Read(const Path& path) override;
        bool Exists(const Path& path) override;
        void Archive(const Path& path) override;
        void Clear(const Path& path) override;
        void Write(const Path& path, const UTF8Text& data, bool replace) override;
        Path CreateProject(const Path& path);
        static Path RecoveryDirectory();
    };
}
