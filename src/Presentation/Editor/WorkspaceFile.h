#pragma once
#include "Layout.h"
#include <filesystem>

namespace FlintEngine::Editor
{
    std::filesystem::path DefaultLayout();
    std::shared_ptr<const UI::Definition> LoadLayout(const std::filesystem::path& path);
}
