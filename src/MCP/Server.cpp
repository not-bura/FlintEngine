#include "Server.h"
#include <algorithm>
#include <iostream>
#include <thread>
#include <stdexcept>

namespace MCP
{
    namespace
    {
        constexpr auto Modern = "2026-07-28";
        constexpr auto VersionKey = "io.modelcontextprotocol/protocolVersion";
        constexpr auto ClientKey = "io.modelcontextprotocol/clientCapabilities";

        struct Error
        {
            int code;
            std::string message;
            Json data = nullptr;
        };

        Json Text(const std::string& text, bool failed)
        {
            return { { "content", Json::array({ { { "type", "text" }, { "text", text } } }) }, { "isError", failed } };
        }

        void Validate(const Json& schema, const Json& args)
        {
            if (!args.is_object())
            {
                throw Error{ -32602, "Expected arguments object" };
            }
            for (const auto& key : schema.at("required"))
            {
                if (!args.contains(key.get<std::string>()))
                {
                    throw std::invalid_argument("Missing field: " + key.get<std::string>());
                }
            }
            const auto& _properties = schema.at("properties");
            for (const auto& [key, value] : args.items())
            {
                if (!_properties.contains(key))
                {
                    throw std::invalid_argument("Unknown field: " + key);
                }
                const auto _valid = [](const Json& item)
                {
                    return item.is_string() && !item.get_ref<const std::string&>().empty() &&
                           item.get_ref<const std::string&>().find('\0') == std::string::npos;
                };
                const bool _list = _properties.at(key).at("type") == "array";
                if (_list ? !value.is_array() || value.empty() || !std::all_of(value.begin(), value.end(), _valid)
                          : !_valid(value))
                {
                    throw std::invalid_argument("Invalid field: " + key);
                }
            }
        }
    }

    Server::Server(std::string name, std::string version)
        : m_info{ { "name", name }, { "version", version } }
    {
    }

    void Server::Register(std::string name, std::string description, std::initializer_list<Field> fields, Handler call,
                          bool readOnly)
    {
        Json _properties = Json::object();
        Json _required = Json::array();
        for (const auto& field : fields)
        {
            Json _type = { { "type", "string" }, { "minLength", 1 } };
            if (field.type == Field::Type::TextList)
            {
                _type = { { "type", "array" }, { "items", _type }, { "minItems", 1 } };
            }
            _type["description"] = field.description;
            _properties[field.name] = _type;
            if (field.required)
            {
                _required.push_back(field.name);
            }
        }
        const Json _schema = { { "type", "object" },
                               { "properties", _properties },
                               { "required", _required },
                               { "additionalProperties", false } };
        const Json _annotations = { { "readOnlyHint", readOnly },
                                    { "destructiveHint", false },
                                    { "openWorldHint", false } };
        Json _definition = { { "name", name },
                             { "description", description },
                             { "inputSchema", _schema },
                             { "annotations", _annotations } };
        if (!m_tools.emplace(name, Tool{ std::move(_definition), std::move(call) }).second)
        {
            throw std::logic_error("Duplicate tool: " + name);
        }
    }

    Json Server::Call(const Json& params)
    {
        if (!params.contains("name") || !params.at("name").is_string())
        {
            throw Error{ -32602, "Expected tool name" };
        }
        const auto _tool = m_tools.find(params.at("name").get<std::string>());
        if (_tool == m_tools.end())
        {
            throw Error{ -32602, "Unknown tool" };
        }
        const auto _args = params.value("arguments", Json::object());
        try
        {
            Validate(_tool->second.definition.at("inputSchema"), _args);
            std::this_thread::sleep_until(m_nextCall);
            m_nextCall = std::chrono::steady_clock::now() + std::chrono::milliseconds(10);
            return Text(_tool->second.call(_args), false);
        }
        catch (const std::exception& error)
        {
            return Text(error.what(), true);
        }
    }

    Json Server::Dispatch(const std::string& method, const Json& params)
    {
        const Json _legacy = { "2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05" };
        const Json _capabilities = { { "tools", Json::object() } };
        const auto _meta = params.value("_meta", Json::object());
        if (!_meta.is_object())
        {
            throw Error{ -32602, "Invalid metadata" };
        }
        const bool _modern = _meta.contains(VersionKey);
        if (_modern)
        {
            if (_meta.at(VersionKey) != Modern)
            {
                throw Error{ -32022,
                             "Unsupported protocol version",
                             { { "requested", _meta.at(VersionKey) }, { "supported", Json::array({ Modern }) } } };
            }
            if (!_meta.contains(ClientKey) || !_meta.at(ClientKey).is_object())
            {
                throw Error{ -32602, "Expected client capabilities" };
            }
            if (method == "server/discover")
            {
                return { { "resultType", "complete" },
                         { "supportedVersions", Json::array({ Modern }) },
                         { "capabilities", _capabilities },
                         { "_meta", { { "io.modelcontextprotocol/serverInfo", m_info } } } };
            }
        }
        else if (method == "initialize")
        {
            if (!params.contains("protocolVersion") || !params.at("protocolVersion").is_string())
            {
                throw Error{ -32602, "Expected protocolVersion" };
            }
            auto _version = params.at("protocolVersion");
            if (std::find(_legacy.begin(), _legacy.end(), _version) == _legacy.end())
            {
                _version = _legacy.front();
            }
            m_initialized = true;
            return { { "protocolVersion", _version }, { "capabilities", _capabilities }, { "serverInfo", m_info } };
        }
        else if (!m_initialized && method != "ping")
        {
            throw Error{ -32600, "Initialize first or supply protocol metadata" };
        }

        Json _result = Json::object();
        if (method == "tools/list")
        {
            _result["tools"] = Json::array();
            for (const auto& [name, tool] : m_tools)
            {
                _result["tools"].push_back(tool.definition);
            }
        }
        else if (method == "tools/call")
        {
            _result = Call(params);
        }
        else if (method != "ping")
        {
            throw Error{ -32601, "Method not found" };
        }
        if (_modern)
        {
            _result["resultType"] = "complete";
        }
        return _result;
    }

    Json Server::Handle(const std::string& message)
    {
        Json _response = { { "jsonrpc", "2.0" }, { "id", nullptr } };
        try
        {
            const auto _depthLimit = [](int depth, Json::parse_event_t, Json&)
            {
                if (depth > 64)
                {
                    throw Error{ -32600, "Request nesting too deep" };
                }
                return true;
            };
            const auto _request = Json::parse(message, _depthLimit, false);
            if (_request.is_discarded())
            {
                throw Error{ -32700, "Parse error" };
            }
            if (!_request.is_object() || !_request.contains("jsonrpc") || _request.at("jsonrpc") != "2.0" ||
                !_request.contains("method") || !_request.at("method").is_string())
            {
                throw Error{ -32600, "Invalid request" };
            }
            if (!_request.contains("id"))
            {
                return nullptr;
            }
            const auto& _id = _request.at("id");
            if (!_id.is_number_integer() && !_id.is_string())
            {
                throw Error{ -32600, "Invalid id" };
            }
            _response["id"] = _id;
            const auto _params = _request.value("params", Json::object());
            if (!_params.is_object())
            {
                throw Error{ -32602, "Expected params object" };
            }
            _response["result"] = Dispatch(_request.at("method").get<std::string>(), _params);
        }
        catch (const Error& error)
        {
            _response["error"] = { { "code", error.code }, { "message", error.message } };
            if (!error.data.is_null())
            {
                _response["error"]["data"] = error.data;
            }
        }
        catch (const std::exception&)
        {
            _response["error"] = { { "code", -32603 }, { "message", "Internal error" } };
        }
        return _response;
    }

    void Serve(Server& server, std::istream& input, std::ostream& output)
    {
        std::string _line;
        while (std::getline(input, _line))
        {
            const auto _reply = server.Handle(_line);
            if (!_reply.is_null())
            {
                output << _reply.dump(-1, ' ', false, Json::error_handler_t::replace) << '\n' << std::flush;
            }
        }
    }
}
