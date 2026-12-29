#include "particle_physics.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifdef _OPENMP
#include <omp.h>
#else
#error "Compile this benchmark with OpenMP enabled (for example, g++ -fopenmp)."
#endif

namespace {
constexpr float dt = 1.0f / 360.0f;  // same slowed physics step as the rendered scene
constexpr float gravity = 9.81f;
constexpr int substepsPerFrame = 3;

struct Particle {
    float x, y, z;
    float vx, vy, vz;
};

std::vector<Particle> makeParticles(std::size_t count) {
    std::vector<Particle> particles(count);
    for (std::size_t i = 0; i < count; ++i) {
        const float f = static_cast<float>(i);
        particles[i] = {
            0.01f * std::fmod(f * 0.75487766f, 20.0f),
            0.01f * std::fmod(f * 0.56984029f, 20.0f),
            0.01f * std::fmod(f * 0.43857902f, 20.0f),
            1.5f * std::sin(f * 0.013f),
            2.0f + std::cos(f * 0.017f),
            1.5f * std::cos(f * 0.011f),
        };
    }
    return particles;
}

void updateSerial(std::vector<Particle>& particles, int iterations) {
    for (int step = 0; step < iterations; ++step) {
        for (Particle& p : particles)
            integrateParticle(p.x, p.y, p.z, p.vx, p.vy, p.vz, dt, gravity);
    }
}

void updateParallel(std::vector<Particle>& particles, int iterations) {
    const int count = static_cast<int>(particles.size());
    for (int step = 0; step < iterations; ++step) {
        #pragma omp parallel for schedule(static)
        for (int i = 0; i < count; ++i) {
            Particle& p = particles[static_cast<std::size_t>(i)];
            integrateParticle(p.x, p.y, p.z, p.vx, p.vy, p.vz, dt, gravity);
        }
    }
}

double checksum(const std::vector<Particle>& particles) {
    double result = 0.0;
    for (const Particle& p : particles)
        result += p.x + p.y + p.z + p.vx + p.vy + p.vz;
    return result;
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

template <typename Update>
std::pair<double, double> measure(const std::vector<Particle>& initial,
                                  int iterations, int repeats, Update update) {
    std::vector<double> milliseconds;
    double finalChecksum = 0.0;
    for (int repeat = 0; repeat < repeats; ++repeat) {
        std::vector<Particle> particles = initial;
        const auto start = std::chrono::steady_clock::now();
        update(particles, iterations);
        const auto stop = std::chrono::steady_clock::now();
        milliseconds.push_back(
            std::chrono::duration<double, std::milli>(stop - start).count());
        finalChecksum = checksum(particles);  // consume results outside the timed section
    }
    return {median(milliseconds), finalChecksum};
}

int parsePositive(const char* value, const char* name) {
    const long parsed = std::stol(value);
    if (parsed <= 0 || parsed > std::numeric_limits<int>::max())
        throw std::runtime_error(std::string(name) + " must be a positive integer");
    return static_cast<int>(parsed);
}
}  // namespace

int main(int argc, char** argv) {
    try {
        const int iterations = argc > 1 ? parsePositive(argv[1], "iterations") : 1000;
        const int repeats = argc > 2 ? parsePositive(argv[2], "repeats") : 5;
        const int maxThreads = omp_get_max_threads();
        std::vector<std::size_t> counts;
        if (argc > 3) {
            for (int i = 3; i < argc; ++i) {
                const int count = parsePositive(argv[i], "particle_count");
                counts.push_back(static_cast<std::size_t>(count));
            }
        } else {
            counts = {1000, 5000, 10000, 50000};
        }

        omp_set_dynamic(0);
        std::cout << "particles,threads,iterations,repeats,serial_ms,parallel_ms,speedup,"
                     "serial_steps_per_sec,parallel_steps_per_sec,parallel_fps_equivalent\n";
        std::cout << std::fixed << std::setprecision(3);

        for (const std::size_t count : counts) {
            if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw std::runtime_error("particle_count is too large for the OpenMP loop");
            const std::vector<Particle> initial = makeParticles(count);
            const auto serial = measure(initial, iterations, repeats, updateSerial);
            for (int threads = 1; threads <= maxThreads; ++threads) {
                omp_set_num_threads(threads);
                // Warm up OpenMP before timing so library initialization is not charged
                // only to the first parallel measurement.
                std::vector<Particle> warmup = initial;
                updateParallel(warmup, 1);
                const auto parallel = measure(initial, iterations, repeats, updateParallel);
                const double tolerance = std::max(1.0, std::abs(serial.second)) * 1e-6;
                if (std::abs(serial.second - parallel.second) > tolerance)
                    throw std::runtime_error("serial and parallel results do not match");

                const double speedup = serial.first / parallel.first;
                const double serialStepsPerSecond = iterations * 1000.0 / serial.first;
                const double parallelStepsPerSecond = iterations * 1000.0 / parallel.first;
                const double fpsEquivalent = parallelStepsPerSecond / substepsPerFrame;
                std::cout << count << ',' << threads << ',' << iterations << ',' << repeats
                          << ',' << serial.first << ',' << parallel.first << ',' << speedup
                          << ',' << serialStepsPerSecond << ',' << parallelStepsPerSecond
                          << ',' << fpsEquivalent << '\n';
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
