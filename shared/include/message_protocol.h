#pragma once
#include <QString>

namespace ds::protocol {
inline constexpr int Version = 1;
inline constexpr int MaxMessageBytes = 1024 * 1024;
inline constexpr const char* GraphEventsFifo = "/tmp/ds_graph_events.fifo";
inline constexpr const char* GraphToBankerFifo = "/tmp/ds_graph_to_banker.fifo";
inline constexpr const char* GraphToRecoveryFifo = "/tmp/ds_graph_to_recovery.fifo";
inline constexpr const char* BankerEventsFifo = "/tmp/ds_banker_events.fifo";
inline constexpr const char* BankerToRecoveryFifo = "/tmp/ds_banker_to_recovery.fifo";
inline constexpr const char* RecoveryEventsFifo = "/tmp/ds_recovery_events.fifo";
inline constexpr const char* RecoveryToBankerFifo = "/tmp/ds_recovery_to_banker.fifo";
inline constexpr const char* RecoveryToGraphFifo = "/tmp/ds_recovery_to_graph.fifo";

// JSON Lines contract: one UTF-8 JSON object followed by '\n'.
// Required envelope fields: protocol_version, message_id, timestamp_utc,
// source, target, event, snapshot_version, payload.
}
