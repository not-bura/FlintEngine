#pragma once
#include "Domain/Collections/Span.hpp"
#include "Presentation/Editor/Commands.h"
#include "Domain/Std/Streams.h"

namespace FlintEngine::Editor
{
    void PrintVersions(FlintStd::ostream& output);
    void PrintCommands(const Commands& commands, FlintStd::ostream& output);
    void PrintQuery(Action action, const Path& path, const Commands& commands, FlintStd::ostream& output);
    void EditCopy(const Path& input, const Path& destination, const Commands& commands,
                  Span<const UTF8Text> tokens, FlintStd::ostream& output);
}
