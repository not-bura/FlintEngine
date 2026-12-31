#include "Tools.h"
#include <iostream>
#include <winrt/base.h>

int wmain(int count, wchar_t** args)
{
    try
    {
        if (count != 2 || !std::filesystem::is_directory(args[1]))
        {
            std::cerr << "Usage: flint-mcp <workspace-directory>\n";
            return 2;
        }
        winrt::init_apartment();
        MCP::Server _server("flint", "2.0.0");
        FlintEngine::RegisterTools(_server, std::filesystem::canonical(args[1]));
        MCP::Serve(_server, std::cin, std::cout);
        return 0;
    }
    catch (const winrt::hresult_error& error)
    {
        std::cerr << winrt::to_string(error.message()) << '\n';
        return 1;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
