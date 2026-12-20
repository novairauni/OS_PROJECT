#pragma once
#include <cstdint>
#include <string>

namespace ds {
// Shared JSON Lines message metadata. The payload is serialized JSON text;
// never transmit the raw memory representation of a C++ object.
struct IpcMessage {
    int protocolVersion{1};
    std::string messageId;
    std::string incidentId;
    std::uint64_t sequence{};
    std::string timestampUtc;
    std::string source;
    std::string target;
    std::string event;
    std::uint64_t snapshotVersion{};
    std::string payloadJson;
};
}
