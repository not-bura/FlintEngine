#pragma once
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Presentation/UI/UI.h"
#include "Domain/IO/Path.h"

namespace FlintEngine::Editor
{
    FlintStd::shared_ptr<const UI::Definition> Parse(FlintStd::string_view source, FlintStd::string_view styles = {});
    Path DefaultLayout();
    FlintStd::shared_ptr<const UI::Definition> LoadLayout(const Path& path);
}
