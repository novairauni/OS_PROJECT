#pragma once
#include <cstddef>

namespace ds {
struct PerformanceMetrics {
    double elapsedMilliseconds{};
    std::size_t visitedNodes{};
    std::size_t processedEdges{};
    std::size_t detectedCycles{};
    std::size_t detectedProcesses{};
    std::size_t estimatedMemoryBytes{};
};
}
