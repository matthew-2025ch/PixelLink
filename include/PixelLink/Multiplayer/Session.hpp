#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace PixelLink::Multiplayer {
using Bytes = std::vector<std::uint8_t>;
inline constexpr std::size_t MAX_PAYLOAD = 64 * 1024;

// One reliable ordered message channel per peer. Socket implementations own
// stream framing, partial reads/writes, connection establishment and encryption.
// Calls must be nonblocking; a false Send means backpressure/disconnection.
class ITransport {
public:
    virtual ~ITransport() = default;
    virtual bool Send(std::span<const std::uint8_t> message) = 0;
    [[nodiscard]] virtual std::optional<Bytes> Receive() = 0;
    [[nodiscard]] virtual bool Connected() const = 0;
    virtual void Close() noexcept = 0;
};
[[nodiscard]] std::pair<std::unique_ptr<ITransport>, std::unique_ptr<ITransport>>
    MakeLocalTransportPair(std::size_t queueCapacity = 128);

enum class MessageKind : std::uint8_t { Hello = 1, Event = 2, Bye = 3 };
struct Message {
    MessageKind kind = MessageKind::Event;
    std::uint64_t epoch = 0;
    std::uint32_t player = 0;
    std::uint64_t sequence = 0, tick = 0;
    Bytes payload;
};
// Explicit little-endian, versioned wire format. No native struct serialization.
[[nodiscard]] Bytes Encode(const Message& message);
[[nodiscard]] Message Decode(std::span<const std::uint8_t> bytes);

struct SessionSpec {
    std::string coreId, coreVersion;
    std::string protocolId; // e.g. gb.serial / nes.input-lockstep
    std::uint32_t protocolVersion = 1;
    std::string gameProfile; // Game/topology compatibility profile, not a forced ROM hash.
    std::uint32_t playerCount = 2;
    // Protocol-owned emulated time; GB T-cycles and NES frames can use different bases.
    std::uint64_t ticksPerSecondNumerator = 1, ticksPerSecondDenominator = 1;
    bool operator==(const SessionSpec&) const = default;
};
struct SessionConfig {
    SessionSpec spec;
    std::uint64_t epoch = 0;
    std::uint32_t localPlayer = 0, remotePlayer = 1;
};

// Console-specific causal scheduling lives here, outside transport/session.
// GB implementations must synchronize native serial edges before advancing
// machines; NES implementations can synchronize controller input per frame.
// OnRemoteEvent must validate payloads and may throw to fault the session.
// The implementation owns any core references and must outlive PeerSession.
class ISynchronizer {
public:
    virtual ~ISynchronizer() = default;
    virtual void OnRemoteEvent(std::uint32_t player, std::uint64_t tick,
                               std::span<const std::uint8_t> payload) = 0;
};

enum class SessionState { Idle, Negotiating, Ready, Closed, Faulted };
// A channel to one stable peer slot. A future room/coordinator composes several
// channels; this layer never assigns hardware master roles or renumbers slots.
class PeerSession {
public:
    PeerSession(SessionConfig config, std::unique_ptr<ITransport> transport, ISynchronizer& synchronizer);
    ~PeerSession();
    PeerSession(const PeerSession&) = delete;
    PeerSession& operator=(const PeerSession&) = delete;
    bool Start();
    void Poll();
    bool SendEvent(std::uint64_t tick, std::span<const std::uint8_t> payload);
    void Close() noexcept;
    [[nodiscard]] SessionState State() const noexcept { return state_; }
    [[nodiscard]] const std::string& Error() const noexcept { return error_; }
private:
    SessionConfig config_;
    std::unique_ptr<ITransport> transport_;
    ISynchronizer& synchronizer_;
    SessionState state_ = SessionState::Idle;
    std::string error_;
    std::uint64_t outgoing_ = 0, incoming_ = 0, lastSentTick_ = 0, lastReceivedTick_ = 0;
    bool Send(MessageKind kind, std::uint64_t tick, Bytes payload);
    bool Fail(std::string error);
};
} // namespace PixelLink::Multiplayer
