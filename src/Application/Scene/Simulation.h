#pragma once

namespace FlintEngine::Runtime
{
    struct Simulation
    {
        double elapsed = 0;
        double distance = 0;
        bool aligned = false;

        void Advance(float seconds)
        {
            elapsed += seconds;
            if (!aligned)
            {
                distance += seconds;
            }
        }
    };
}
