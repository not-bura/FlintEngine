#pragma once
#include <chrono>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <map>
#include <string>
#include <vector>
#include <winrt/Windows.Data.Json.h>

namespace MCP
{
    using Arguments = std::map<std::string, std::vector<std::string>>;
    using Handler = std::function<std::string(const Arguments&)>;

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
        using JSONObject = winrt::Windows::Data::Json::JsonObject;

        struct Tool
        {
            JSONObject definition;
            std::vector<Field> fields;
            Handler call;
        };
        std::map<std::string, Tool> m_tools;
        JSONObject m_info;
        bool m_initialized = false;
        std::chrono::steady_clock::time_point m_nextCall = std::chrono::steady_clock::time_point::min();

        JSONObject Dispatch(const std::string& method, const JSONObject& params);
        JSONObject Call(const JSONObject& params);

    public:
        Server(std::string name, std::string version);
        void Register(std::string name, std::string description, std::initializer_list<Field> fields, Handler call,
                      bool readOnly = true);
        std::string Handle(const std::string& message);
    };

    void Serve(Server& server, std::istream& input, std::ostream& output);
}
