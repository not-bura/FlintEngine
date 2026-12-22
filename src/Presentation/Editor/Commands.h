#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Domain/IO/Path.h"
#include "Application/Editor/Actions.h"
#include <map>

namespace FlintEngine::Editor
{
    using Commands = FlintStd::map<FlintStd::string, Action, FlintStd::less<>>;
    Commands LoadCommands(const Path& directory);
    Commands LoadCommands();
}
