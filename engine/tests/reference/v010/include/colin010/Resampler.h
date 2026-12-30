// My Man Colin engine: up to and down from the oversampled rate.
//
// Both use the same linear-phase low-pass filter (a windowed sinc with a Kaiser window, designed for the project's sample
// rate as in TESALATOR's Decimator): everything that would fold back below 20 kHz is removed by about 100 dB. New here:
// the filter's length is chosen so that its delay is a whole number of project samples, the same at every Quality.

#pragma once
#include <vector>

namespace colin010
{
    class Lowpass
    {
    public:
        void design (double baseRate, int factor);
        static int delayFor (double baseRate);              // project samples, the same for every factor
        int factor() const { return fac; }
        const std::vector<float>& taps() const { return t; }
    private:
        int fac = 4;
        std::vector<float> t;
    };

    class Down
    {
    public:
        void prepare (const Lowpass& filter);
        void reset();
        float process (const float* in);                    // 'factor' oversampled samples in, one out
    private:
        std::vector<float> h, buf;
        int fac = 4, pos = 0;
    };

    class Up
    {
    public:
        void prepare (const Lowpass& filter);
        void reset();
        void process (float x, float* out);                 // one sample in, 'factor' oversampled samples out
    private:
        std::vector<float> h, buf;                          // h: one row of taps per oversampled sample
        int fac = 4, len = 0, pos = 0;
    };
} // namespace colin010
