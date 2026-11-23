#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>

#include <PixelLink/Core/CoreRegistry.hpp>
#include <PixelLink/GameBoy/GameBoyCore.hpp>
#include <PixelLink/Multiplayer/Session.hpp>
#include <PixelLink/Test/TestFramework.hpp>
#include <PixelLink/Test/TestRunner.hpp>
#include <PixelLink/TestUtils/TestCore.hpp>

namespace {
using namespace PixelLink;
using namespace PixelLink::Multiplayer;
void Throws(const std::function<void()>& call) {
    bool threw = false; try { call(); } catch (const std::exception&) { threw = true; } CHECK(threw);
}
struct Fixture {
    std::filesystem::path path = std::filesystem::temp_directory_path() /
        ("pixellink-architecture-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Fixture() { std::filesystem::create_directories(path); }
    ~Fixture() { std::error_code ec; std::filesystem::remove_all(path, ec); }
};
void RegistryAndHeadlessCores() {
    Fixture fixture;
    const auto gb = fixture.path / "game.gb", nes = fixture.path / "game.NES";
    std::vector<char> rom(32768, 0); rom[0x100] = static_cast<char>(0xC3); rom[0x102] = 1;
    { std::ofstream file(gb, std::ios::binary); file.write(rom.data(), rom.size()); }
    { std::ofstream file(nes); file << "FAKENES"; }
    Core::CoreRegistry registry;
    Throws([&] { (void)registry.CreateDefault(); });
    registry.Register(std::make_shared<GameBoy::GameBoyCoreFactory>());
    registry.Register(std::make_shared<TestUtils::TestCoreFactory>());
    Throws([&] { registry.Register(std::make_shared<TestUtils::TestCoreFactory>()); });
    CHECK(registry.Supports(nes)); CHECK(!registry.Supports(fixture.path / "unknown.sfc"));
    CHECK(registry.Inspect(gb).coreId == "gb"); CHECK(registry.Inspect(nes).coreId == "test.nes");
    CHECK(std::filesystem::directory_iterator(fixture.path) != std::filesystem::directory_iterator{});
    CHECK(!std::filesystem::exists(fixture.path / "game.sav"));
    auto first = registry.Create("gb"), second = registry.Create("gb");
    first->LoadROM(gb); second->LoadROM(gb);
    GameBoy::GetMachine(*first).GetBus().Write(0xC000, 0x75);
    CHECK(GameBoy::GetMachine(*second).GetBus().Read(0xC000) == 0);
    first->RunFrame();
    CHECK(first->Video().width == 160 && first->Video().height == 144);
    CHECK(first->Video().pixels.size() == 160 * 144);
    first->LoadROM(gb); CHECK(GameBoy::GetMachine(*first).GetBus().Read(0xC000) == 0);
    auto other = registry.Create(registry.Inspect(nes).coreId); other->LoadROM(nes); other->RunFrame();
    CHECK(other->Video().width == 320 && other->Video().height == 240);
    CHECK(other->Info().framesPerSecond == 50.0 && other->Info().inputPorts == 2);
    Core::InputState input; input.a = true; other->SetInput(1, input);
    CHECK(dynamic_cast<TestUtils::TestCore&>(*other).inputs[1].a);
    CHECK(!dynamic_cast<TestUtils::TestCore&>(*other).inputs[0].a);
    Throws([&] { (void)registry.Create("missing"); });
}
struct Recorder final : ISynchronizer {
    std::vector<Message> events;
    bool reject = false;
    void OnRemoteEvent(std::uint32_t player, std::uint64_t tick, std::span<const std::uint8_t> payload) override {
        if (reject) throw std::runtime_error("Protocol rejected payload");
        events.push_back({MessageKind::Event, 0, player, 0, tick, Bytes(payload.begin(), payload.end())});
    }
};
void IndependentSaveProfiles() {
    Fixture fixture;
    const auto romPath = fixture.path / "shared.gb";
    std::vector<char> rom(32768, 0); rom[0x147] = 0x10; rom[0x149] = 2;
    { std::ofstream file(romPath, std::ios::binary); file.write(rom.data(), rom.size()); }
    const std::vector<char> originalSave(8192, static_cast<char>(0x99));
    { std::ofstream file(fixture.path / "shared.sav", std::ios::binary); file.write(originalSave.data(), originalSave.size()); }
    const Core::LoadOptions firstProfile{fixture.path / "profiles/player-1"}, secondProfile{fixture.path / "profiles/player-2"};
    GameBoy::GameBoyCore first, second;
    first.LoadROM(romPath, firstProfile); second.LoadROM(romPath, secondProfile);
    CHECK(!std::filesystem::exists(firstProfile.saveDirectory));
    first.Machine().GetCartridge().Write(0, 0x0A); second.Machine().GetCartridge().Write(0, 0x0A);
    CHECK(first.Machine().GetCartridge().Read(0xA000) == 0); // No implicit copying of the user's original save.
    first.Machine().GetCartridge().Write(0xA000, 0x21); second.Machine().GetCartridge().Write(0xA000, 0x72);
    first.Save(); second.Save();
    CHECK(std::ifstream(firstProfile.saveDirectory / "shared.sav", std::ios::binary).get() == 0x21);
    CHECK(std::ifstream(secondProfile.saveDirectory / "shared.sav", std::ios::binary).get() == 0x72);
    CHECK(std::filesystem::file_size(firstProfile.saveDirectory / "shared.rtc") == 19);
    CHECK(std::filesystem::file_size(secondProfile.saveDirectory / "shared.rtc") == 19);
    CHECK(!std::filesystem::exists(fixture.path / "shared.rtc"));
    CHECK(std::ifstream(fixture.path / "shared.sav", std::ios::binary).get() == 0x99);
    first.LoadROM(romPath, firstProfile); first.Machine().GetCartridge().Write(0, 0x0A);
    CHECK(first.Machine().GetCartridge().Read(0xA000) == 0x21);
    CHECK(second.Machine().GetCartridge().Read(0xA000) == 0x72);
}
SessionConfig Config(std::uint32_t local = 0) {
    return {{"gb", "dmg-1", "gb.serial", 1, "test-game/cable", 2, 4'194'304, 1}, 42, local, 1 - local};
}
struct ManualPeer {
    Recorder recorder;
    std::unique_ptr<ITransport> remote;
    std::unique_ptr<PeerSession> session;
    ManualPeer() {
        auto pair = MakeLocalTransportPair(); remote = std::move(pair.second);
        session = std::make_unique<PeerSession>(Config(), std::move(pair.first), recorder);
        CHECK(session->Start());
        auto hello = Decode(*remote->Receive()); hello.player = 1;
        CHECK(remote->Send(Encode(hello))); session->Poll(); CHECK(session->State() == SessionState::Ready);
    }
    void Inject(Message message) { CHECK(remote->Send(Encode(message))); session->Poll(); }
};
void WireValidation() {
    const Message message{MessageKind::Event, 0x123456789ABCDEFull, 3, 123, 987654321, {0, 255, 7}};
    auto bytes = Encode(message); const auto result = Decode(bytes);
    CHECK(result.epoch == message.epoch && result.player == 3 && result.sequence == 123 && result.tick == 987654321 && result.payload == message.payload);
    CHECK(bytes.size() == 43); CHECK(bytes[0] == 'P' && bytes[8] == 0xEF);
    for (std::size_t length = 0; length < bytes.size(); ++length) Throws([&] { (void)Decode(std::span(bytes).first(length)); });
    auto corrupt = bytes; corrupt[4] = 2; Throws([&] { (void)Decode(corrupt); });
    corrupt = bytes; corrupt[6] = 255; Throws([&] { (void)Decode(corrupt); });
    corrupt = bytes; corrupt.push_back(0); Throws([&] { (void)Decode(corrupt); });
    auto large = message; large.payload.resize(MAX_PAYLOAD + 1); Throws([&] { (void)Encode(large); });
}
void ReusableSessions() {
    for (const bool nes : {false, true}) {
        auto pair = MakeLocalTransportPair(); Recorder firstRecorder, secondRecorder;
        auto firstConfig = Config(), secondConfig = Config(1);
        if (nes) {
            firstConfig.spec = {"nes", "test-1", "nes.input-lockstep", 1, "test-game/two-controllers", 2, 60, 1};
            secondConfig.spec = firstConfig.spec;
        }
        PeerSession first(firstConfig, std::move(pair.first), firstRecorder), second(secondConfig, std::move(pair.second), secondRecorder);
        CHECK(!first.SendEvent(0, {})); CHECK(first.Start()); CHECK(second.Start()); first.Poll(); second.Poll();
        CHECK(first.State() == SessionState::Ready && second.State() == SessionState::Ready);
        const Bytes payload{0x81, 0xAA, 0x55}; CHECK(first.SendEvent(512, payload)); CHECK(second.SendEvent(512, {payload.data(), 1}));
        first.Poll(); second.Poll(); CHECK(secondRecorder.events.size() == 1 && firstRecorder.events.size() == 1);
        CHECK(secondRecorder.events[0].tick == 512 && secondRecorder.events[0].payload == payload);
        CHECK(secondRecorder.events[0].player == 0 && firstRecorder.events[0].player == 1);
        first.Close(); second.Poll(); CHECK(second.State() == SessionState::Closed);
    }
}
void CompatibilityAndFailureHandling() {
    for (unsigned mismatch = 0; mismatch < 7; ++mismatch) {
        auto pair = MakeLocalTransportPair(); Recorder a, b; auto config = Config(1);
        switch(mismatch) {
        case 0: config.spec.coreId = "nes"; break;
        case 1: config.spec.coreVersion = "other"; break;
        case 2: config.spec.protocolId = "other"; break;
        case 3: ++config.spec.protocolVersion; break;
        case 4: config.spec.gameProfile = "other"; break;
        case 5: config.spec.playerCount = 4; break;
        case 6: config.spec.ticksPerSecondNumerator = 60; break;
        }
        PeerSession first(Config(), std::move(pair.first), a), second(config, std::move(pair.second), b);
        CHECK(first.Start()); CHECK(second.Start()); first.Poll(); CHECK(first.State() == SessionState::Faulted);
    }
    { ManualPeer peer;
      peer.Inject({MessageKind::Event, 41, 1, 1, 100, {9}}); CHECK(peer.recorder.events.empty());
      peer.Inject({MessageKind::Event, 42, 1, 1, 100, {9}}); CHECK(peer.recorder.events.size() == 1);
      peer.Inject({MessageKind::Event, 42, 1, 1, 100, {9}}); CHECK(peer.session->State() == SessionState::Faulted); }
    { ManualPeer peer; peer.Inject({MessageKind::Event, 42, 0, 1, 100, {}}); CHECK(peer.session->State() == SessionState::Faulted); }
    { ManualPeer peer; peer.Inject({MessageKind::Event, 42, 1, 1, 100, {}});
      peer.Inject({MessageKind::Event, 42, 1, 2, 99, {}}); CHECK(peer.session->State() == SessionState::Faulted); }
    { ManualPeer peer; peer.recorder.reject = true; peer.Inject({MessageKind::Event, 42, 1, 1, 1, {}}); CHECK(peer.session->State() == SessionState::Faulted); }
    { ManualPeer peer; peer.remote->Close(); peer.session->Poll(); CHECK(peer.session->State() == SessionState::Faulted); }
    { ManualPeer peer; CHECK(peer.remote->Send(Bytes{1,2,3})); peer.session->Poll(); CHECK(peer.session->State() == SessionState::Faulted); }
    { ManualPeer peer; CHECK(peer.session->SendEvent(100, {})); CHECK(!peer.session->SendEvent(99, {})); CHECK(peer.session->State() == SessionState::Faulted); }
}
void BoundedTransport() {
    auto pair = MakeLocalTransportPair(1);
    CHECK(pair.first->Send(Bytes{1,2,3})); CHECK(!pair.first->Send(Bytes{4}));
    CHECK(pair.second->Receive() == std::optional<Bytes>(Bytes{1,2,3})); CHECK(!pair.second->Receive());
    CHECK(pair.first->Send(Bytes{4})); pair.second.reset(); CHECK(!pair.first->Connected()); CHECK(!pair.first->Send(Bytes{5}));
    ManualPeer peer;
    for (unsigned i=0;i<128;++i) CHECK(peer.session->SendEvent(i, {}));
    CHECK(!peer.session->SendEvent(129, {})); CHECK(peer.session->State() == SessionState::Faulted);
}
}
int main() {
    return PixelLink::Test::RunTestProgram("ArchitectureTest", "Reusable Core and Multiplayer Tests", [] {
        PixelLink::Test::run("Registry / headless independent console cores", RegistryAndHeadlessCores);
        PixelLink::Test::run("Core / per-player battery RAM and RTC isolation", IndependentSaveProfiles);
        PixelLink::Test::run("Multiplayer / portable wire format and malformed messages", WireValidation);
        PixelLink::Test::run("Multiplayer / reuse for native-link and frame-input protocols", ReusableSessions);
        PixelLink::Test::run("Multiplayer / negotiation, stale traffic, ordering and disconnect", CompatibilityAndFailureHandling);
        PixelLink::Test::run("Multiplayer / bounded nonblocking transport and backpressure", BoundedTransport);
    });
}
