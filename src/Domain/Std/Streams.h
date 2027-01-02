#pragma once

#include "Domain/Std/Text.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <locale>
#include <sstream>

namespace FlintStd
{
    using std::cerr;
    using std::cout;
    using std::endl;
    using std::flush;
    using std::getline;
    using std::ifstream;
    using std::ios;
    using std::ios_base;
    using std::istream;
    using std::istreambuf_iterator;
    using std::istringstream;
    using std::locale;
    using std::ofstream;
    using std::ostream;
    using std::ostringstream;
    using std::quoted;
    using std::setprecision;
    using std::streamoff;
    using std::wcin;
    using std::ws;
}

namespace FlintEngine
{
    std::ostream& operator << (std::ostream& output, UTF8Char value);
    std::ostream& operator << (std::ostream& output, UTF8StringView value);
    std::istream& operator >> (std::istream& input, UTF8String& value);
}

namespace FlintStd
{
    istream& getline(istream& input, FlintEngine::UTF8String& value);
    inline auto quoted(FlintEngine::UTF8StringView value)
    {
        return std::quoted(std::string_view(value.data(), value.size()));
    }

    struct QuotedString
    {
        FlintEngine::UTF8String& value;
    };

    QuotedString quoted(FlintEngine::UTF8String& value);
    ostream& operator << (ostream& output, QuotedString field);
    istream& operator >> (istream& input, QuotedString field);
}
