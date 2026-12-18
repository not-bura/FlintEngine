#pragma once
#include "Domain/IO/Path.h"
#include "Application/Editor/Actions.h"
#include <map>

namespace FlintEngine::Editor
{
    using Commands = std::map<std::string, Action, std::less<>>;
    Commands LoadCommands(const Path& directory);
    Commands LoadCommands();
}
