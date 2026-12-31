#include "Domain/Version.h"

using namespace FlintEngine;

constexpr Version EXAMPLE{ 1, 2, 345 };
constexpr Version MAXIMUM{ 65535, 65535, 4294967295u };
static_assert(EXAMPLE.Value() == 0x0001000200000159ull);
static_assert(EXAMPLE.LittleEndian() == Version::Bytes{ 0x59, 1, 0, 0, 2, 0, 1, 0 });
static_assert(Version::FromLittleEndian(EXAMPLE.LittleEndian()) == EXAMPLE);
static_assert(MAXIMUM.Value() == ~ui8{});
static_assert(Version{ 1, 2, 0 } > Version{ 1, 1, 4294967295u });
static_assert(Version{ 2, 0, 0 } > Version{ 1, 65535, 4294967295u });

int main()
{
    if (EXAMPLE.ToString() != "1.2.345" || MAXIMUM.ToString() != "65535.65535.4294967295" ||
        Version::Parse(MAXIMUM.ToString()) != MAXIMUM || Version::Parse("0.0.0") != Version{ 0, 0, 0 })
    {
        return 1;
    }
    for (auto _text : { "", "1", "1.2", "-1.2.3", "1..3", "1.2.3x", "65536.0.0", "1.65536.0", "0.0.4294967296" })
    {
        if (Version::Parse(_text))
        {
            return 2;
        }
    }
    return 0;
}
