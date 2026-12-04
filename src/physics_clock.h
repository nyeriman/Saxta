#pragma once

#include <algorithm>

class PhysicsClock {
public:
    static constexpr double step = 1.0 / 60.0;

    int Advance(double elapsed) {
        constexpr int maxSteps = 6;
        pending_ = std::min(pending_ + std::max(0.0, elapsed), maxSteps * step);
        const int steps = std::min(maxSteps, static_cast<int>((pending_ + 1e-9) / step));
        pending_ = std::max(0.0, pending_ - steps * step);
        return steps;
    }

    void Reset() { pending_ = 0; }

private:
    double pending_ = 0;
};
