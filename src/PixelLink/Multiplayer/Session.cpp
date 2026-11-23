#include <array>
#include <deque>
#include <limits>
#include <mutex>
#include <stdexcept>

#include <PixelLink/Multiplayer/Session.hpp>

namespace PixelLink::Multiplayer {
namespace {
constexpr std::size_t HEADER_SIZE = 40;
void Put(Bytes& out, std::uint64_t value, const unsigned count) {
    for (unsigned i = 0; i < count; ++i) out.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}
struct Reader {
    std::span<const std::uint8_t> bytes;
    std::size_t position = 0;
    std::uint64_t Get(const unsigned count) {
        if (count > bytes.size() - position) throw std::runtime_error("Truncated session message");
        std::uint64_t value = 0;
        for (unsigned i = 0; i < count; ++i) value |= std::uint64_t{bytes[position++]} << (i * 8);
        return value;
    }
    std::string Text() {
        const auto count = Get(2);
        if (count > 512 || count > bytes.size() - position) throw std::runtime_error("Invalid session descriptor");
        std::string result(bytes.begin() + position, bytes.begin() + position + count);
        position += static_cast<std::size_t>(count); return result;
    }
};
void Text(Bytes& out, const std::string& value) {
    if (value.size() > 512) throw std::invalid_argument("Session descriptor is too long");
    Put(out, value.size(), 2); out.insert(out.end(), value.begin(), value.end());
}
Bytes Describe(const SessionSpec& spec) {
    Bytes bytes;
    Text(bytes, spec.coreId); Text(bytes, spec.coreVersion); Text(bytes, spec.protocolId); Text(bytes, spec.gameProfile);
    Put(bytes, spec.protocolVersion, 4); Put(bytes, spec.playerCount, 4);
    Put(bytes, spec.ticksPerSecondNumerator, 8); Put(bytes, spec.ticksPerSecondDenominator, 8);
    return bytes;
}
SessionSpec ReadSpec(const Bytes& bytes) {
    Reader reader{bytes}; SessionSpec spec;
    spec.coreId = reader.Text(); spec.coreVersion = reader.Text(); spec.protocolId = reader.Text(); spec.gameProfile = reader.Text();
    spec.protocolVersion = static_cast<std::uint32_t>(reader.Get(4)); spec.playerCount = static_cast<std::uint32_t>(reader.Get(4));
    spec.ticksPerSecondNumerator = reader.Get(8); spec.ticksPerSecondDenominator = reader.Get(8);
    if (reader.position != bytes.size()) throw std::runtime_error("Trailing session descriptor data");
    return spec;
}
struct LocalChannel {
    mutable std::mutex mutex;
    std::array<std::deque<Bytes>, 2> inbox;
    std::array<bool, 2> open{true, true};
    std::size_t capacity = 0;
};
class LocalTransport final : public ITransport {
public:
    LocalTransport(std::shared_ptr<LocalChannel> channel, const std::size_t side) : channel_(std::move(channel)), side_(side) {}
    ~LocalTransport() override { Close(); }
    bool Send(const std::span<const std::uint8_t> bytes) override {
        std::lock_guard lock(channel_->mutex);
        auto& queue = channel_->inbox[1 - side_];
        if (!channel_->open[side_] || !channel_->open[1-side_] || queue.size() >= channel_->capacity || bytes.size() > MAX_PAYLOAD + HEADER_SIZE) return false;
        queue.emplace_back(bytes.begin(), bytes.end()); return true;
    }
    std::optional<Bytes> Receive() override {
        std::lock_guard lock(channel_->mutex);
        auto& queue = channel_->inbox[side_];
        if (!channel_->open[side_] || queue.empty()) return std::nullopt;
        auto bytes = std::move(queue.front()); queue.pop_front(); return bytes;
    }
    bool Connected() const override {
        std::lock_guard lock(channel_->mutex); return channel_->open[0] && channel_->open[1];
    }
    void Close() noexcept override {
        std::lock_guard lock(channel_->mutex); channel_->open[side_] = false; channel_->inbox[side_].clear();
    }
private:
    std::shared_ptr<LocalChannel> channel_;
    std::size_t side_;
};
}

std::pair<std::unique_ptr<ITransport>, std::unique_ptr<ITransport>> MakeLocalTransportPair(const std::size_t queueCapacity) {
    if (queueCapacity == 0 || queueCapacity > 4096) throw std::invalid_argument("Invalid transport queue capacity");
    auto channel = std::make_shared<LocalChannel>(); channel->capacity = queueCapacity;
    return {std::make_unique<LocalTransport>(channel, 0), std::make_unique<LocalTransport>(channel, 1)};
}
Bytes Encode(const Message& message) {
    if (message.payload.size() > MAX_PAYLOAD) throw std::invalid_argument("Session message exceeds payload limit");
    const auto kind = static_cast<std::uint8_t>(message.kind);
    if (kind < 1 || kind > 3) throw std::invalid_argument("Invalid session message kind");
    Bytes bytes{'P','X','L','K'};
    Put(bytes, 1, 2); Put(bytes, kind, 1); Put(bytes, 0, 1);
    Put(bytes, message.epoch, 8); Put(bytes, message.player, 4); Put(bytes, message.sequence, 8); Put(bytes, message.tick, 8);
    Put(bytes, message.payload.size(), 4); bytes.insert(bytes.end(), message.payload.begin(), message.payload.end()); return bytes;
}
Message Decode(const std::span<const std::uint8_t> bytes) {
    if (bytes.size() < HEADER_SIZE || bytes.size() > HEADER_SIZE + MAX_PAYLOAD) throw std::runtime_error("Invalid session message size");
    Reader reader{bytes};
    if (reader.Get(4) != 0x4B4C5850 || reader.Get(2) != 1) throw std::runtime_error("Unsupported session wire protocol");
    const auto kind = reader.Get(1);
    if (kind < 1 || kind > 3 || reader.Get(1) != 0) throw std::runtime_error("Invalid session message header");
    Message message; message.kind = static_cast<MessageKind>(kind); message.epoch = reader.Get(8);
    message.player = static_cast<std::uint32_t>(reader.Get(4)); message.sequence = reader.Get(8); message.tick = reader.Get(8);
    const auto length = reader.Get(4);
    if (length != bytes.size() - reader.position) throw std::runtime_error("Invalid session payload length");
    message.payload.assign(bytes.begin() + reader.position, bytes.end()); return message;
}

PeerSession::PeerSession(SessionConfig config, std::unique_ptr<ITransport> transport, ISynchronizer& synchronizer)
    : config_(std::move(config)), transport_(std::move(transport)), synchronizer_(synchronizer) {
    const auto& spec = config_.spec;
    if (!transport_ || !config_.epoch || spec.coreId.empty() || spec.coreVersion.empty() || spec.protocolId.empty() || spec.gameProfile.empty() ||
        !spec.protocolVersion || !spec.ticksPerSecondNumerator || !spec.ticksPerSecondDenominator || spec.playerCount < 2 || spec.playerCount > 16 ||
        config_.localPlayer >= spec.playerCount || config_.remotePlayer >= spec.playerCount || config_.localPlayer == config_.remotePlayer)
        throw std::invalid_argument("Invalid multiplayer session configuration");
    (void)Describe(spec);
}
PeerSession::~PeerSession() { Close(); }
bool PeerSession::Fail(std::string error) {
    error_ = std::move(error); state_ = SessionState::Faulted; transport_->Close(); return false;
}
bool PeerSession::Send(const MessageKind kind, const std::uint64_t tick, Bytes payload) {
    if (outgoing_ == std::numeric_limits<std::uint64_t>::max()) return Fail("Session sequence exhausted");
    try {
        if (!transport_->Send(Encode({kind, config_.epoch, config_.localPlayer, outgoing_, tick, std::move(payload)})))
            return Fail("Transport disconnected or send queue is full");
        ++outgoing_; return true;
    } catch (const std::exception& e) { return Fail(e.what()); }
}
bool PeerSession::Start() {
    if (state_ != SessionState::Idle) return false;
    state_ = SessionState::Negotiating; return Send(MessageKind::Hello, 0, Describe(config_.spec));
}
void PeerSession::Poll() {
    if (state_ != SessionState::Negotiating && state_ != SessionState::Ready) return;
    try {
        // Bound work per host iteration so a busy peer cannot block UI/events.
        for (unsigned i = 0; i < 64; ++i) {
            const auto bytes = transport_->Receive(); if (!bytes) break;
            const auto message = Decode(*bytes);
            if (message.epoch != config_.epoch) continue; // Traffic from a previous room/reset.
            if (message.player != config_.remotePlayer || message.sequence != incoming_ || incoming_ == std::numeric_limits<std::uint64_t>::max())
                throw std::runtime_error("Unexpected peer slot or message sequence");
            ++incoming_;
            if (message.kind == MessageKind::Hello) {
                if (state_ != SessionState::Negotiating || message.tick != 0 || ReadSpec(message.payload) != config_.spec)
                    throw std::runtime_error("Incompatible core, game profile, topology or synchronization protocol");
                state_ = SessionState::Ready;
            } else if (message.kind == MessageKind::Bye) {
                state_ = SessionState::Closed; transport_->Close(); return;
            } else {
                if (state_ != SessionState::Ready || message.tick < lastReceivedTick_) throw std::runtime_error("Unordered emulated-time event");
                synchronizer_.OnRemoteEvent(message.player, message.tick, message.payload);
                lastReceivedTick_ = message.tick;
            }
        }
        if (!transport_->Connected()) (void)Fail("Peer disconnected; emulation must remain paused");
    } catch (const std::exception& e) { (void)Fail(e.what()); }
}
bool PeerSession::SendEvent(const std::uint64_t tick, const std::span<const std::uint8_t> payload) {
    if (state_ != SessionState::Ready) return false;
    if (tick < lastSentTick_ || payload.size() > MAX_PAYLOAD) return Fail("Invalid emulated-time event");
    if (!Send(MessageKind::Event, tick, Bytes(payload.begin(), payload.end()))) return false;
    lastSentTick_ = tick; return true;
}
void PeerSession::Close() noexcept {
    if (state_ == SessionState::Closed || state_ == SessionState::Faulted) return;
    try { if (state_ != SessionState::Idle) (void)Send(MessageKind::Bye, lastSentTick_, {}); } catch (...) {}
    transport_->Close();
    if (state_ != SessionState::Faulted) state_ = SessionState::Closed;
}
} // namespace PixelLink::Multiplayer
