#pragma once

#include <filesystem>

namespace FlintStd
{
    namespace filesystem
    {
        using std::filesystem::absolute;
        using std::filesystem::canonical;
        using std::filesystem::copy;
        using std::filesystem::copy_file;
        using std::filesystem::copy_options;
        using std::filesystem::create_directories;
        using std::filesystem::create_directory;
        using std::filesystem::directory_iterator;
        using std::filesystem::equivalent;
        using std::filesystem::exists;
        using std::filesystem::file_size;
        using std::filesystem::filesystem_error;
        using std::filesystem::is_directory;
        using std::filesystem::is_regular_file;
        using std::filesystem::path;
        using std::filesystem::recursive_directory_iterator;
        using std::filesystem::remove;
        using std::filesystem::remove_all;
        using std::filesystem::rename;
        using std::filesystem::temp_directory_path;
    }
}
