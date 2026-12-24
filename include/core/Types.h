#pragma once

#include <cstdint>
#include <optional>
#include <set>
#include <string>

namespace dualheadsets {

using DeviceId = std::string;
using NodeId = std::string;

enum class Profile {
    Unknown,
    A2dpSink,
    HfpAudioGateway
};

enum class CallEvent {
    Incoming,
    Connecting,
    Active,
    Ended,
    Failed
};

struct DeviceSnapshot {
    DeviceId id;
    std::string displayName;
    std::string address;
    bool paired = false;
    bool aclConnected = false;
    bool servicesResolved = false;
    std::set<Profile> advertisedAudioRoles;
    Profile activeProfile = Profile::Unknown;
    std::optional<NodeId> playbackNode;
    std::optional<NodeId> captureNode;
};

enum class State {
    Disconnected,
    ConnectingBoth,
    A2dpPreparing,
    A2dpBoth,
    CallSelection,
    HfpSwitching,
    HfpReady,
    CallActive,
    RestoringA2dp,
    Degraded,
    Error
};

struct TransitionId {
    std::uint64_t value = 0;
};

} // namespace dualheadsets
