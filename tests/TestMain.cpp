#include "Test.h"

#include <cstring>

namespace test
{
namespace { int failures = 0; }

std::vector<Case>& registry() { static std::vector<Case> cases; return cases; }

void fail (const char* file, int line, const std::string& message)
{
    if (++failures <= 60)
        std::cout << "    FAILED " << file << ":" << line << "  " << message << "\n";
}

double toneLevel (const std::vector<double>& x, double frequency, double fs, std::size_t from, std::size_t count)
{
    if (count == 0) count = x.size() - from;
    double re = 0.0, im = 0.0, window = 0.0;
    for (std::size_t i = 0; i < count; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * M_PI * static_cast<double> (i) / static_cast<double> (count));
        const double angle = 2.0 * M_PI * frequency * static_cast<double> (i) / fs;
        re += w * x[from + i] * std::cos (angle);
        im += w * x[from + i] * std::sin (angle);
        window += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / window;
}

double rms (const std::vector<double>& x, std::size_t from, std::size_t count)
{
    if (count == 0) count = x.size() - from;
    double sum = 0.0;
    for (std::size_t i = 0; i < count; ++i) sum += x[from + i] * x[from + i];
    return std::sqrt (sum / static_cast<double> (count));
}

double brightness (const std::vector<double>& x, double fs)
{
    double difference = 0.0, energy = 1e-30;
    for (std::size_t i = 1; i < x.size(); ++i)
    {
        difference += (x[i] - x[i - 1]) * (x[i] - x[i - 1]);
        energy += x[i] * x[i];
    }
    return std::sqrt (difference / energy) * fs / (2.0 * M_PI);
}
} // namespace test

int main (int argc, char** argv)
{
    int executed = 0, failedCases = 0;
    for (const auto& c : test::registry())
    {
        if (argc > 1 && c.group != argv[1])
            continue;
        const int before = test::failures;
        std::cout << "[" << c.group << "] " << c.name << std::endl;
        c.run();
        ++executed;
        failedCases += test::failures != before;
    }
    std::cout << executed << " tests, " << failedCases << " failed\n";
    return executed == 0 || failedCases != 0;
}
