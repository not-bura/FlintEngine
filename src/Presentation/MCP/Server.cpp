#include "Server.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <algorithm>
#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace MCP
{
    using namespace winrt::Windows::Data::Json;

    namespace
    {
        constexpr auto MODERN = L"2026-07-28";
        constexpr auto VERSION_KEY = L"io.modelcontextprotocol/protocolVersion";
        constexpr auto CLIENT_KEY = L"io.modelcontextprotocol/clientCapabilities";
        constexpr auto MAX_DEPTH = 64;

        struct Error
        {
            int code;
            const char* message;
            JsonObject data = nullptr;
        };

        JsonValue String(const std::string& text)
        {
            return JsonValue::CreateStringValue(winrt::to_hstring(text));
        }

        JsonObject Object(std::initializer_list<std::pair<winrt::hstring, IJsonValue>> fields)
        {
            JsonObject _object;
            for (const auto& [key, value] : fields)
            {
                _object.SetNamedValue(key, value);
            }
            return _object;
        }

        JsonArray Single(const IJsonValue& value)
        {
            JsonArray _array;
            _array.Append(value);
            return _array;
        }

        JsonObject Options(const JsonObject& parent, const winrt::hstring& key, const char* error)
        {
            if (!parent.HasKey(key))
            {
                return JsonObject();
            }
            const auto _value = parent.Lookup(key);
            if (_value.ValueType() != JsonValueType::Object)
            {
                throw Error{ -32602, error };
            }
            return _value.GetObject();
        }

        JsonObject Text(const std::string& text, bool failed)
        {
            const auto _item = Object({ { L"type", String("text") }, { L"text", String(text) } });
            return Object({ { L"content", Single(_item) }, { L"isError", JsonValue::CreateBooleanValue(failed) } });
        }

        Arguments Validate(const std::vector<Field>& fields, const JsonObject& args)
        {
            Arguments _result;
            for (const auto& field : fields)
            {
                const auto _key = winrt::to_hstring(field.name);
                if (!args.HasKey(_key))
                {
                    if (field.required)
                    {
                        throw std::invalid_argument("Missing field: " + field.name);
                    }
                    continue;
                }

                auto& _values = _result[field.name];
                const auto _append = [&](const IJsonValue& item)
                {
                    if (item.ValueType() != JsonValueType::String)
                    {
                        throw std::invalid_argument("Invalid field: " + field.name);
                    }
                    const auto _text = winrt::to_string(item.GetString());
                    if (_text.empty() || _text.find('\0') != std::string::npos)
                    {
                        throw std::invalid_argument("Invalid field: " + field.name);
                    }
                    _values.push_back(_text);
                };
                const auto _value = args.Lookup(_key);
                if (field.type == Field::Type::Text)
                {
                    _append(_value);
                }
                else
                {
                    if (_value.ValueType() != JsonValueType::Array || !_value.GetArray().Size())
                    {
                        throw std::invalid_argument("Invalid field: " + field.name);
                    }
                    for (const auto& item : _value.GetArray())
                    {
                        _append(item);
                    }
                }
            }
            for (const auto& entry : args)
            {
                const auto _key = winrt::to_string(entry.Key());
                if (!_result.contains(_key))
                {
                    throw std::invalid_argument("Unknown field: " + _key);
                }
            }
            return _result;
        }

        // NOTE: Windows.Data.Json stores numbers as doubles. Keep integer IDs exact across the round trip.
        std::string_view CheckEnvelope(std::string_view input)
        {
            constexpr auto SPACE = " \t\r\n";
            int _depth = 0;
            std::string_view _id;
            for (std::size_t i = 0; i < input.size(); ++i)
            {
                const auto _ch = input[i];
                if (_ch == '{' || _ch == '[')
                {
                    if (++_depth > MAX_DEPTH)
                    {
                        throw Error{ -32600, "Request nesting too deep" };
                    }
                }
                else if (_ch == '}' || _ch == ']')
                {
                    --_depth;
                }
                else if (_ch == '"')
                {
                    const auto _start = i;
                    while (++i < input.size() && input[i] != '"')
                    {
                        if (input[i] == '\\')
                        {
                            ++i;
                        }
                    }
                    if (_depth != 1 || i >= input.size())
                    {
                        continue;
                    }
                    const auto _colon = input.find_first_not_of(SPACE, i + 1);
                    if (_colon == input.npos || input[_colon] != ':')
                    {
                        continue;
                    }
                    const auto _key = input.substr(_start, i - _start + 1);
                    if (_key != R"("id")")
                    {
                        JsonValue _decoded = nullptr;
                        if (_key.find('\\') == input.npos || !JsonValue::TryParse(winrt::to_hstring(_key), _decoded) ||
                            _decoded.GetString() != L"id")
                        {
                            continue;
                        }
                    }
                    const auto _first = input.find_first_not_of(SPACE, _colon + 1);
                    if (_first != input.npos)
                    {
                        _id = input.substr(_first, input.find_first_of(",} \t\r\n", _first) - _first);
                    }
                }
            }
            return _id;
        }

        std::string RequestID(const IJsonValue& value, std::string_view token)
        {
            if (value.ValueType() == JsonValueType::String)
            {
                return winrt::to_string(value.Stringify());
            }
            if (value.ValueType() == JsonValueType::Number && !token.empty())
            {
                const auto _end = token.data() + token.size();
                unsigned long long _number = 0;
                const bool _negative = token.front() == '-';
                const auto _result = std::from_chars(token.data() + _negative, _end, _number);
                if (_result.ec == std::errc() && _result.ptr == _end && (!_negative || _number <= (1ull << 63)))
                {
                    return std::string(token);
                }
            }
            throw Error{ -32600, "Invalid id" };
        }
    }

    Server::Server(std::string name, std::string version)
        : m_info(Object({ { L"name", String(name) }, { L"version", String(version) } }))
    {
    }

    void Server::Register(std::string name, std::string description, std::initializer_list<Field> fields, Handler call,
                          bool readOnly)
    {
        JsonObject _properties;
        JsonArray _required;
        for (const auto& field : fields)
        {
            auto _type = Object({ { L"type", String("string") }, { L"minLength", JsonValue::CreateNumberValue(1) } });
            if (field.type == Field::Type::TextList)
            {
                _type = Object({ { L"type", String("array") }, { L"items", _type },
                                 { L"minItems", JsonValue::CreateNumberValue(1) } });
            }
            _type.SetNamedValue(L"description", String(field.description));
            _properties.SetNamedValue(winrt::to_hstring(field.name), _type);
            if (field.required)
            {
                _required.Append(String(field.name));
            }
        }
        const auto _schema = Object({ { L"type", String("object") }, { L"properties", _properties },
                                      { L"required", _required },
                                      { L"additionalProperties", JsonValue::CreateBooleanValue(false) } });
        const auto _annotations = Object({ { L"readOnlyHint", JsonValue::CreateBooleanValue(readOnly) },
                                           { L"destructiveHint", JsonValue::CreateBooleanValue(false) },
                                           { L"openWorldHint", JsonValue::CreateBooleanValue(false) } });
        const auto _definition = Object({ { L"name", String(name) }, { L"description", String(description) },
                                          { L"inputSchema", _schema }, { L"annotations", _annotations } });
        if (!m_tools.emplace(name, Tool{ _definition, fields, std::move(call) }).second)
        {
            throw std::logic_error("Duplicate tool: " + name);
        }
    }

    JsonObject Server::Call(const JsonObject& params)
    {
        if (!params.HasKey(L"name") || params.Lookup(L"name").ValueType() != JsonValueType::String)
        {
            throw Error{ -32602, "Expected tool name" };
        }
        const auto _tool = m_tools.find(winrt::to_string(params.GetNamedString(L"name")));
        if (_tool == m_tools.end())
        {
            throw Error{ -32602, "Unknown tool" };
        }
        const auto _args = Options(params, L"arguments", "Expected arguments object");
        try
        {
            const auto _validated = Validate(_tool->second.fields, _args);
            std::this_thread::sleep_until(m_nextCall);
            m_nextCall = std::chrono::steady_clock::now() + std::chrono::milliseconds(10);
            return Text(_tool->second.call(_validated), false);
        }
        catch (const std::exception& error)
        {
            return Text(error.what(), true);
        }
    }

    JsonObject Server::Dispatch(const std::string& method, const JsonObject& params)
    {
        const auto _capabilities = Object({ { L"tools", JsonObject() } });
        const auto _meta = Options(params, L"_meta", "Invalid metadata");
        const bool _modern = _meta.HasKey(VERSION_KEY);
        if (_modern)
        {
            const auto _versions = Single(JsonValue::CreateStringValue(MODERN));
            if (_meta.Lookup(VERSION_KEY).ValueType() != JsonValueType::String ||
                _meta.GetNamedString(VERSION_KEY) != MODERN)
            {
                throw Error{ -32022, "Unsupported protocol version",
                             Object({ { L"requested", _meta.Lookup(VERSION_KEY) }, { L"supported", _versions } }) };
            }
            if (!_meta.HasKey(CLIENT_KEY) || _meta.Lookup(CLIENT_KEY).ValueType() != JsonValueType::Object)
            {
                throw Error{ -32602, "Expected client capabilities" };
            }
            if (method == "server/discover")
            {
                const auto _info = Object({ { L"io.modelcontextprotocol/serverInfo", m_info } });
                return Object({ { L"resultType", String("complete") }, { L"supportedVersions", _versions },
                                { L"capabilities", _capabilities }, { L"_meta", _info } });
            }
        }
        else if (method == "initialize")
        {
            if (!params.HasKey(L"protocolVersion") || params.Lookup(L"protocolVersion").ValueType() != JsonValueType::String)
            {
                throw Error{ -32602, "Expected protocolVersion" };
            }
            constexpr std::wstring_view LEGACY[]{ L"2025-11-25", L"2025-06-18", L"2025-03-26", L"2024-11-05" };
            auto _version = params.GetNamedString(L"protocolVersion");
            if (std::find(std::begin(LEGACY), std::end(LEGACY), std::wstring_view(_version)) == std::end(LEGACY))
            {
                _version = winrt::hstring(LEGACY[0]);
            }
            m_initialized = true;
            return Object({ { L"protocolVersion", JsonValue::CreateStringValue(_version) },
                            { L"capabilities", _capabilities }, { L"serverInfo", m_info } });
        }
        else if (!m_initialized && method != "ping")
        {
            throw Error{ -32600, "Initialize first or supply protocol metadata" };
        }

        JsonObject _result;
        if (method == "tools/list")
        {
            JsonArray _tools;
            for (const auto& [name, tool] : m_tools)
            {
                _tools.Append(tool.definition);
            }
            _result.SetNamedValue(L"tools", _tools);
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
            _result.SetNamedValue(L"resultType", String("complete"));
        }
        return _result;
    }

    std::string Server::Handle(const std::string& message)
    {
        std::string _id = "null";
        JsonObject _body;
        bool _failed = false;
        try
        {
            const auto _token = CheckEnvelope(message);
            JsonValue _value = nullptr;
            if (!JsonValue::TryParse(winrt::to_hstring(message), _value))
            {
                throw Error{ -32700, "Parse error" };
            }
            if (_value.ValueType() != JsonValueType::Object)
            {
                throw Error{ -32600, "Invalid request" };
            }
            const auto _request = _value.GetObject();
            if (!_request.HasKey(L"jsonrpc") || _request.Lookup(L"jsonrpc").ValueType() != JsonValueType::String ||
                _request.GetNamedString(L"jsonrpc") != L"2.0" || !_request.HasKey(L"method") ||
                _request.Lookup(L"method").ValueType() != JsonValueType::String)
            {
                throw Error{ -32600, "Invalid request" };
            }
            if (!_request.HasKey(L"id"))
            {
                return {};
            }
            _id = RequestID(_request.Lookup(L"id"), _token);
            const auto _params = Options(_request, L"params", "Expected params object");
            _body = Dispatch(winrt::to_string(_request.GetNamedString(L"method")), _params);
        }
        catch (const Error& error)
        {
            _failed = true;
            _body = Object({ { L"code", JsonValue::CreateNumberValue(error.code) },
                             { L"message", String(error.message) } });
            if (error.data)
            {
                _body.SetNamedValue(L"data", error.data);
            }
        }
        catch (...)
        {
            _failed = true;
            _body = Object({ { L"code", JsonValue::CreateNumberValue(-32603) },
                             { L"message", String("Internal error") } });
        }
        return R"({"jsonrpc":"2.0","id":)" + _id + (_failed ? R"(,"error":)" : R"(,"result":)") +
               winrt::to_string(_body.Stringify()) + "}";
    }

    void Serve(Server& server, std::istream& input, std::ostream& output)
    {
        std::string _line;
        while (std::getline(input, _line))
        {
            const auto _reply = server.Handle(_line);
            if (!_reply.empty())
            {
                output << _reply << '\n' << std::flush;
            }
        }
    }
}
