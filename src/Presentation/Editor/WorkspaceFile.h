#pragma once
#include "Layout.h"
#include "Domain/IO/Path.h"

namespace FlintEngine::Editor
{
    Path DefaultLayout();
    std::shared_ptr<const UI::Definition> LoadLayout(const Path& path);
}
