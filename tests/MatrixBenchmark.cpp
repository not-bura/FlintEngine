#include "Domain/Math/Matrix4x4.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <array>

using namespace FlintEngine;

static constexpr int count = 1024;
using Block = std::array<Matrix4x4, count>;

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
void Multiply(const Block& a, const Block& b, Block& result, int mode)
{
    for (int i = 0; i < count; ++i)
    {
        if (mode == 0)
        {
            for (int j = 0; j < 16; j += 4)
            {
                for (int k = 0; k < 4; ++k)
                {
                    const auto& _a = a[i].m_values;
                    const auto& _b = b[i].m_values;
                    result[i].m_values[j + k] =
                        _a[k] * _b[j] + _a[k + 4] * _b[j + 1] + _a[k + 8] * _b[j + 2] + _a[k + 12] * _b[j + 3];
                }
            }
        }
        else
        {
            result[i] = mode == 2 ? a[i].MultiplyAffine(b[i]) : a[i] * b[i];
        }
    }
}

int main()
{
    Block _a, _b, _out;
    for (int i = 0; i < count; ++i)
    {
        _a[i] = Matrix4x4::RotationX(i * 0.01f);
        _b[i] = Matrix4x4::RotationY(i * 0.03f);
        _b[i].SetTranslation(i * 0.1f, 2, 7);
    }
    constexpr const char* _names[]{ "Reference", "General", "Affine" };
    double _checksums[3]{};
    double _times[3][9]{};
    for (int j = 0; j < 9; ++j)
    {
        for (int k = 0; k < 3; ++k)
        {
            const auto _mode = (k + j) % 3;
            const auto _start = std::chrono::steady_clock::now();
            for (int i = 0; i < 2000; ++i)
            {
                _a[0].m_values[12] = float(i);
                Multiply(_a, _b, _out, _mode);
            }
            const auto _elapsed = std::chrono::steady_clock::now() - _start;
            _times[_mode][j] = std::chrono::duration<double, std::nano>(_elapsed).count() / (count * 2000);
            for (const auto& matrix : _out)
            {
                for (float value : matrix.m_values)
                {
                    _checksums[_mode] += value;
                }
            }
        }
    }
    for (int i = 0; i < 3; ++i)
    {
        auto& _samples = _times[i];
        std::sort(_samples, _samples + 9);
        std::printf("%s %.3f ns/product, checksum %.2f\n", _names[i], _samples[4], _checksums[i]);
    }
}
