#pragma once

#include "Domain/Std/Time.h"

#include <chrono>

class ScopedTimer
{
private:
    FlintStd::chrono::high_resolution_clock::time_point m_begin;
    void (*m_callback) (FlintStd::chrono::milliseconds duration);

    ScopedTimer(void (*callback) (FlintStd::chrono::milliseconds duration));

public:
    ScopedTimer(const ScopedTimer&) = delete;
    
    ~ScopedTimer();

    ScopedTimer& operator = (const ScopedTimer&) = delete;

    static ScopedTimer Begin(void (*callback) (FlintStd::chrono::milliseconds duration));
};

ScopedTimer::ScopedTimer(void (*callback) (FlintStd::chrono::milliseconds duration))
    : m_begin(FlintStd::chrono::high_resolution_clock::now())
    , m_callback(callback)
{
}

ScopedTimer::~ScopedTimer()
{
    auto end = FlintStd::chrono::high_resolution_clock::now();
    auto duration = FlintStd::chrono::duration_cast<FlintStd::chrono::milliseconds>(end - m_begin);
    m_callback(duration);
}

ScopedTimer ScopedTimer::Begin(void (*callback) (FlintStd::chrono::milliseconds duration))
{
    return { callback };
}
