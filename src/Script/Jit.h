#pragma once
#include "Script/Assembly.h"

namespace FlintEngine::Script
{
    class JitFunction
    {
    public:
        explicit JitFunction(const Function& source);
        sf4 operator()(sf4 argument, Context context = {}) const;

    private:
        struct Image;
        std::shared_ptr<const Image> m_image;
    };
}
