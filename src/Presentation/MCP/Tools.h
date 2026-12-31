#pragma once
#include "Presentation/MCP/Server.h"
#include <filesystem>

namespace FlintEngine
{
    void RegisterTools(MCP::Server& server, const std::filesystem::path& root);
}
