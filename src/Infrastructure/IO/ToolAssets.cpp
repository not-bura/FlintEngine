#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"

#include "ToolAssets.h"
#include "TextFile.h"
#include <stdexcept>

namespace FlintEngine::IO
{
    namespace
    {
        UTF8Text Folder(ToolAsset kind)
        {
            switch (kind)
            {
            case ToolAsset::Editor:
                return UTF8Text("editor");
            case ToolAsset::Command:
                return UTF8Text("command");
            case ToolAsset::Component:
                return UTF8Text("component");
            case ToolAsset::Icon:
                return UTF8Text("icon");
            }
            throw FlintStd::invalid_argument("Unknown asset category");
        }
    }

    Path AssetDirectory(ToolAsset kind)
    {
        const auto _name = Folder(kind);
        const auto _installed = ExecutableDirectory().Join(UTF8Text("assets")).Join(_name);
        if (FlintStd::filesystem::is_directory(_installed.Native()))
        {
            return _installed;
        }
        return Path::FromNative(FLINT_ASSETS).Join(_name);
    }
}
