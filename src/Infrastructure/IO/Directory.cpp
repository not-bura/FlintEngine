#include "Directory.h"
#include <algorithm>

namespace FlintEngine::IO
{
    std::vector<Entry> ListDirectory(const Path& path)
    {
        std::vector<Entry> _result;
        for (const auto& entry : std::filesystem::directory_iterator(path.Native()))
        {
            std::error_code _error;
            const auto _status = entry.symlink_status(_error);
            const bool _folder = std::filesystem::is_directory(_status);
            if (!_folder && !std::filesystem::is_regular_file(_status))
            {
                continue;
            }
            const auto _bytes = _folder ? 0 : entry.file_size(_error);
            if (!_error)
            {
                _result.push_back({ Path::FromNative(entry.path().filename()).ToUtf8(), _folder, _bytes });
            }
        }
        std::ranges::sort(_result, [](const Entry& a, const Entry& b)
                          { return a.folder != b.folder ? a.folder : a.name < b.name; });
        return _result;
    }
}
