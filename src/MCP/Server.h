#pragma once
#include <chrono>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

namespace MCP
{
    using Json = nlohmann::json;
    using Handler = std::function<std::string(const Json&)>;

    struct Field
    {
        enum class Type
        {
            Text,
            TextList
        };
        std::string name;
        std::string description;
        Type type = Type::Text;
        bool required = true;
    };

    class Server
    {
        struct Tool
        {
            Json definition;
            Handler call;
        };
        std::map<std::string, Tool> m_tools;
        Json m_info;
        bool m_initialized = false;
        Json Dispatch(const std::string& method, const Json& params);
        std::chrono::steady_clock::time_point m_nextCall{};
        Json Call(const Json& params);

    public:
        Server(std::string name, std::string version);
        void Register(std::string name, std::string description, std::initializer_list<Field> fields, Handler call,
                      bool readOnly = true);
        Json Handle(const std::string& message);
    };

    void Serve(Server& server, std::istream& input, std::ostream& output);
}
