#pragma once
namespace ds {
enum class SignalEvent {
    GraphSnapshotRequested,
    BankerRecalculationRequested,
    RecoveryCheckpointRequested,
    ShutdownRequested
};
}
