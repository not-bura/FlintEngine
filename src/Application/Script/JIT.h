#pragma once
#include "Domain/Std/Memory.h"

#include "Domain/Script/Assembly.h"

namespace FlintEngine::Script
{
    class JITFunction
    {
    private:
        struct Image;
        FlintStd::shared_ptr<const Image> m_image;

    public:
        explicit JITFunction(const Function& source);
        sf4 operator () (sf4 argument, Context context = {}) const;
    };
}
