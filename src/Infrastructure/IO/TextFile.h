#pragma once
#include <filesystem>
#include <string>

namespace FlintEngine::IO
{
    std::filesystem::path ExecutableDirectory();
    std::string ReadText(const std::filesystem::path& path);
}
