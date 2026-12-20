#pragma once
#include <cstdint>
#include <string>

namespace ds {
struct WorkerJob {
    std::uint64_t jobId{};
    std::string operation;
    std::string payloadJson;
};
}
