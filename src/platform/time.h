#pragma once

#if defined(DSI_3DS_BUILD)
#include "ctr/ctr_bridge.h"
inline float getTimeS()
{
    return static_cast<float>(static_cast<double>(ctrSystemMicros()) * 1e-6);
}
inline unsigned long long getTimeUS()
{
    return ctrSystemMicros();
}
#else
#include <chrono>

inline float getTimeS()
{
    using namespace std::chrono;
    static const steady_clock::time_point start = steady_clock::now();
    return duration_cast<duration<float>>(steady_clock::now() - start).count();
}

inline unsigned long long getTimeUS()
{
    using namespace std::chrono;
    static const steady_clock::time_point start = steady_clock::now();
    return (unsigned long long)duration_cast<microseconds>(steady_clock::now() - start).count();
}
#endif
