#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"

#include "Directory.h"
#include <algorithm>

namespace FlintEngine::IO
{
    FlintEngine::List<Entry> ListDirectory(const Path& path)
    {
        FlintEngine::List<Entry> _result;

        for (const auto& entry : FlintStd::filesystem::directory_iterator(path.Native()))
        {
            FlintStd::error_code _error;
            const auto _status = entry.symlink_status(_error);
            const bool _folder = FlintStd::filesystem::is_directory(_status);

            if (!_folder && !FlintStd::filesystem::is_regular_file(_status))
            {
                continue;
            }

            const auto _bytes = _folder ? 0 : entry.file_size(_error);
            if (!_error)
            {
                _result.push_back({ Path::FromNative(entry.path().filename()).ToUTF8(), _folder, _bytes });
            }
        }

        FlintStd::ranges::sort(_result, [](const Entry& a, const Entry& b)
            {
                return a.folder != b.folder ? a.folder : a.name < b.name;
            }
        );
        return _result;
    }
}
