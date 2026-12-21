#pragma once
#include "Presentation/UI/UI.h"
#include "Domain/IO/Path.h"

namespace FlintEngine::Editor
{
    std::shared_ptr<const UI::Definition> Parse(std::string_view source, std::string_view styles = {});
    Path DefaultLayout();
    std::shared_ptr<const UI::Definition> LoadLayout(const Path& path);
}
