#include "Tools.h"
#include <iostream>

int wmain(int count, wchar_t** args)
{
    try
    {
        if (count != 2 || !std::filesystem::is_directory(args[1]))
        {
            std::cerr << "Usage: flint-mcp <workspace-directory>\n";
            return 2;
        }
        MCP::Server _server("flint", "2.0.0");
        FlintEngine::RegisterTools(_server, std::filesystem::canonical(args[1]));
        MCP::Serve(_server, std::cin, std::cout);
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
