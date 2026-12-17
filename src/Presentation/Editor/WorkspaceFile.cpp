#include "WorkspaceFile.h"
#include "Infrastructure/IO/TextFile.h"

namespace FlintEngine::Editor
{
    std::filesystem::path DefaultLayout()
    {
        const auto _installed = IO::ExecutableDirectory() / "assets/Editor/Workspace.ui";
        return std::filesystem::exists(_installed) ? _installed : std::filesystem::path(FLINT_LAYOUT);
    }

    std::shared_ptr<const UI::Definition> LoadLayout(const std::filesystem::path& path)
    {
        return Parse(IO::ReadText(path));
    }
}
