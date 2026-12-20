## Stage 1: Game Boy Emulator

1. CPU
   - [x] Registers / Opcodes
   - [x] CB Opcodes
   - [x] Flags
   - [x] Stack
   - [x] Timing
2. Interrupt
   - [x] IE / IF
   - [x] IME
   - [x] EI delay
   - [x] HALT wake
3. Cartridge
   - [x] ROM loading
   - [x] Header
   - [x] ROM ONLY
4. Bus
   - [x] Memory map
   - [x] WRAM
   - [x] Echo RAM
   - [x] VRAM storage
   - [x] OAM storage
   - [x] I/O storage
   - [x] HRAM
   - [x] IE
5. Timer
   - [x] DIV
   - [x] TIMA
   - [x] TMA
   - [x] TAC
   - [x] Timer interrupt
6. Emulator Core
   - [x] GameBoy class
   - [x] Master cycle loop
   - [x] GameBoy owns Timer and Joypad
   - [x] Bus maps hardware devices without owning them
7. PPU
   - Part 1: Timing and state
     - [x] PPU timing
     - [x] LY
     - [x] LCD modes 0 / 1 / 2 / 3
     - [x] VBlank interrupt
     - [x] STAT mode bits
     - [x] LY / LYC coincidence flag
   - Part 2: Background
     - [x] Tile data decoding
     - [x] Tile maps
     - [x] SCX / SCY scrolling
     - [x] BGP palette
     - [x] Framebuffer
   - Part 3: Window
     - [x] Window tile map
     - [x] WX / WY positioning
   - Part 4: Sprites
     - [x] OAM scan
     - [x] 10 sprites per scanline
     - [x] 8x8 / 8x16 sprites
     - [x] X / Y flip
     - [x] OBP0 / OBP1
     - [x] Sprite priority
   - Part 5: PPU accuracy
     - [x] STAT interrupts
     - [x] VRAM / OAM access rules
     - [x] Bus-side CPU VRAM / OAM access enforcement
     - [x] Variable mode 3 timing (SCX, window and sprite fetch penalties; selected Mooneye timing ROMs pass)
     - [x] Dot-stepped BG/window fetcher and BG/OBJ FIFOs; live palette output, scroll discard, window restart and object fetch stalls
8. DMA
   - Part 1: Bus access model
     - [x] Distinguish CPU / PPU / DMA bus access
     - [x] Enforce CPU VRAM / OAM restrictions through Bus
   - Part 2: OAM DMA (FF46)
     - [x] FF46 register / DMA start
     - [x] Copy 160 bytes to OAM
     - [x] DMA transfer timing
     - [x] CPU bus restrictions during DMA
     - [x] DMA restart behavior
     - [x] DMA tests
9. SDL3 Frontend
   - [x] Window
   - [x] Renderer
   - [x] Display framebuffer
   - [x] Emulator main loop integration
   - [x] Run ROM ONLY games with visible graphics
   - [x] Keyboard input forwarding
   - [x] FrontendTest
   - [x] Emulator / ROM / SDL integration test
   - [x] Standalone PixelLink SDL application (Chinese UI; no test executable required)
   - [x] Recursive assests/gameboy library; external ROM imports and opens copy into the library
   - [x] ROM selection, search, refresh, native multi-file import and drag/drop
   - [x] Fresh core per game, enter/exit, pause, mute and focus-loss handling
   - [x] Manual/periodic/exit battery saves, automatic loading and visible failure recovery
   - [x] Atomic save replacement and companion save import without overwrites
   - [x] Bounded DesktopTest for the application, local-game PCM and screenshots
10. Joypad
    - [x] FF00
    - [x] P14 / P15 button group selection
    - [x] Active-low button state
    - [x] Keyboard interaction
    - [x] Joypad interrupt
    - [x] Joypad tests
11. Cartridge Controllers
    - [x] Cartridge RAM
    - [x] MBC1
    - [x] MBC3
    - [x] MBC5
    - [x] Save files

12. Accuracy
    - [x] Test ROM runner and initial Mooneye acceptance tests
    - [x] HALT bug
    - [x] HALT, timer read, and OAM DMA boundary timing regressions
    - [x] Broader hardware accuracy suite (40 Mooneye ROMs integrated into GameBoyTest: CPU, PPU, timer, DMA, serial)
    - [x] HardwareAccuracy::run() registered in TestSuites.hpp; argument-free main runs all selected ROMs
    - [x] Shared spdlog test logging (console, timestamped run files, ten-record retention, case duration and failure diagnostics)
    - [x] TIMA/TMA reload-cycle write behavior and FF46 reads during DMA
    - [x] CPU memory access timing within each instruction and DMA start / restart / completion / source rules
    - [x] PPU mode / sprite / SCX timing, LCD on/off and STAT / LYC / VBlank boundaries covered by the selected suite
    - [x] DMG serial transfer engine, interrupt and DMG ABC post-boot clock phase
    - Accuracy scope and current test instructions are maintained in [README.md](README.md#dmg-准确性与阶段验收). Passing the selected DMG suite does not imply complete CGB/SGB or every hardware-revision quirk.
    - Latest automatic regression (2026-10-25): 211/211 core cases, including 17 FIFO regressions, 40/40 Mooneye and 12/12 Blargg sound ROMs; Debug and Release CTest both pass 2/2.

13. APU
    - [x] Four audio channels: CH1 sweep, CH2 pulse, CH3 wave, CH4 noise
    - [x] Stereo mixer and SDL Audio playback
    - [x] Automatic SDL3.dll deployment for Windows frontend executables
    - [x] Frontend::AudioTest::run() integrated into FrontendTest (SDL dummy driver; restored before the interactive game)
    - [x] Verify local-game stereo PCM and real SDL playback device (Windows WASAPI)
    - [x] Advanced DMG APU accuracy: real DIV falling edges and DIV writes, power/length behavior, trigger quirks, sweep, wave RAM fetch access and retrigger corruption
    - [x] All 12 unmodified Blargg dmg_sound ROMs integrated into GameBoyTest; pinned version and SHA-256 manifest
    - [x] DAC conversion and sample-rate-dependent high-pass filtering
    - [x] User acceptance of sound and battery saves (2026-10-25). Revision-specific analog and zombie-envelope variations remain outside the current DMG test set.

## Stage 2: Local Multi-Instance Game Boy Link Play

### Implementation Checklist

1. Multiplayer Session
   - [ ] Run multiple independent Game Boy instances in one PixelLink process on one Windows PC
   - [ ] Separate CPU, memory, PPU, APU, cartridge, RTC, input and save state for every instance
   - [ ] Per-player ROM selection and player-slot assignment
   - [ ] Two-player Game Link Cable topology
   - [ ] Three- and four-player sessions through an emulated DMG-07 Four Player Adapter
   - [ ] Validate player count and topology against the selected game's supported multiplayer mode
   - [ ] Allow compatible ROM variants where the game supports them; do not require identical ROM hashes for every game
   - [ ] Keep ordinary single-player mode available
2. Serial Port Integration
   - [ ] Expose serial output, clock selection, transfer-active state and timestamped clock events
   - [ ] Replace disconnected incoming-one behavior with connected peer data when a cable is attached
   - [ ] Preserve existing disconnected serial behavior and hardware timing regressions
   - [ ] Sample outgoing bits before shifting either endpoint on a shared clock edge
   - [ ] Support internal / external clock selection, eight-bit full-duplex exchange and completion interrupts
   - [ ] Handle SB / SC writes, transfer cancellation, restart and inactive peers during a transfer
   - [ ] Define and test missing-clock and conflicting-clock behavior without silently assigning a hardware master
   - [ ] Keep link emulation independent of SDL, rendering and future network sockets
3. Shared Emulated-Time Scheduler
   - [ ] Track each instance and link device on a shared T-cycle timeline
   - [ ] Advance all participating devices to link event boundaries before resolving serial effects
   - [ ] Refactor stepping as needed so CPU instruction overshoot cannot consume an unresolved link event
   - [ ] Derive link clocks from emulated hardware time, independently of rendering or wall-clock frame rate
   - [ ] Coordinate CPU, timer, DMA, PPU and APU progression with serial events
   - [ ] Avoid running one complete frame for one instance before servicing its linked peers
   - [ ] Make event ordering reproducible for identical initial states and timestamped input traces
   - [ ] Provide timestamped serial traces for local testing and later network comparison
4. Two-Player Cable
   - [ ] Connect each endpoint's serial output to the other endpoint's input
   - [ ] Share the clock generated by the internally clocked participant with the external-clock participant
   - [ ] Simultaneous send / receive with independent SB registers and interrupt delivery
   - [ ] Attach, detach and reset cables without leaving stale callbacks or endpoint references
   - [ ] Preserve native game link behavior; do not substitute keyboard broadcast or direct game-memory writes
5. DMG-07 Four Player Adapter
   - [ ] Independent adapter device with four stable player ports
   - [ ] Adapter-generated clocks with consoles operating as externally clocked endpoints
   - [ ] Ping / discovery phase, acknowledgements, connection flags and player IDs
   - [ ] RATE / SIZE configuration and supported packet timing
   - [ ] Transition into data transmission and return to ping / discovery
   - [ ] Per-player data collection, buffering and subsequent-packet distribution
   - [ ] Disconnected ports, incomplete replies and session reset handling
   - [ ] Three-player and four-player operation; do not renumber remaining ports automatically
   - [ ] Document approximated or unknown hardware timings and verify them against representative games
6. Multi-Instance Frontend
   - [ ] Create, configure, start and close a local link session from the application UI
   - [ ] Two / three / four viewport layouts with visible player labels
   - [ ] Independent key mappings per player and selectable gamepad assignments
   - [ ] Input routing without one player's keys changing another player's Joypad
   - [ ] Select one player's audio or explicitly mix players with bounded gain
   - [ ] Session-wide pause / resume and single-step diagnostics
   - [ ] Pause the whole session on application focus loss and release all local buttons
   - [ ] Reset / game replacement terminates or explicitly restarts the shared link session
7. ROM and Save Isolation
   - [ ] Distinct writable save profiles per player, including when multiple instances load the same ROM
   - [ ] Separate battery RAM and RTC files; never allow concurrent instances to overwrite one shared save
   - [ ] Explicit import / copy of an existing save into a player profile
   - [ ] Preserve atomic saves, periodic saves and save-failure recovery for each profile
   - [ ] Save / exit reports which player failed and preserves recoverable state
   - [ ] No automatic merging or copying of one player's progress into another player's save
8. Tests and Compatibility
   - [ ] Dedicated bounded `LinkTest` for serial endpoints, cable, scheduler and adapter devices
   - [ ] Synthetic ROMs exercise serial transfers through normal CPU execution and mapped registers
   - [ ] Test bit exchange, clock phase, interrupts, cancellation, restart and disconnected endpoints
   - [ ] Test different CPU instruction lengths, HALT behavior and event-boundary ordering
   - [ ] Test adapter discovery, configuration, port identities and multi-packet exchanges
   - [ ] Test keyboard / gamepad routing, audio selection, session lifecycle and independent save profiles
   - [ ] Maintain a compatibility table: ROM identity / variant, topology, player count, tested mode and result
   - [ ] Complete a real two-player game session and a real compatible three- and four-player game session
   - [ ] Record ROM provenance for test assets; do not commit commercial ROMs or personal saves
   - [ ] Debug / Release core, desktop and link suites pass; retain the existing 211-case core baseline and 52 hardware ROM checks
9. Local Acceptance
   - [ ] One PC runs two instances through a complete native multiplayer connection and gameplay flow
   - [ ] One PC runs three and four instances through the matching adapter-supported multiplayer flow
   - [ ] At least 30 minutes of continuous play for both cable and four-player adapter topologies
   - [ ] Pause / resume, focus loss, disconnect and session restart do not corrupt link state or saves
   - [ ] Repeat a recorded session with reproducible link traces
   - [ ] All players can save and reload their own progress without overwriting another profile
   - [ ] README documents controls, save profiles, supported multiplayer modes and known limitations

### Delivery Order

| Milestone | Work | Exit Condition |
| --- | --- | --- |
| L1 | Serial endpoint interface and shared-time scheduler | CPU-driven synthetic link tests pass without SDL or sockets |
| L2 | Two-instance cable | A supported two-player game completes its native link handshake and gameplay |
| L3 | DMG-07 adapter | Compatible games work with three and four independent instances |
| L4 | Multi-viewport UI, input, audio and save profiles | Local users can configure and play without diagnostic tools |
| L5 | Regression and sustained gameplay | Local acceptance checklist and compatibility records are complete |

### Hardware Scope

| Topology | Players | Requirement |
| --- | --- | --- |
| Game Link Cable | 2 | The game supports ordinary two-console serial link play |
| DMG-07 Four Player Adapter | Up to 4 | The game explicitly supports the adapter protocol |
| Other accessories / protocols | Future extension | Separate research, implementation and acceptance; not implied by having more instances |

The first supported multiplayer target is DMG-compatible link software. CGB-only fast serial, GBA multiplayer, infrared, SGB shared-console multiplayer and unlimited player counts are outside this stage. More instances cannot add multiplayer support to a single-player game.

References: [Pan Docs: Serial Data Transfer](https://github.com/gbdev/pandocs/blob/master/src/Serial_Data_Transfer_%28Link_Cable%29.md), [Pan Docs: Four Player Adapter](https://github.com/gbdev/pandocs/blob/master/src/Four_Player_Adapter.md).

## Stage 3: Network Game Boy Link Play — LAN and WAN

### Implementation Checklist

1. Network Session Model
   - [ ] Reuse Stage 2's serial endpoint, topology and emulated-time event model across computers
   - [ ] Each participating PC runs its assigned Game Boy instance locally with its own ROM, screen, audio, input and saves
   - [ ] Assign stable player slots to participating PCs; support two-player cable and three- / four-player adapter sessions
   - [ ] Session coordinator orders shared link events; for adapter sessions, owns the single logical adapter state
   - [ ] Keep network coordination roles separate from the Game Boy's serial clock role and adapter port numbers
   - [ ] Exchange protocol / core version, timing settings, ROM identities and compatibility information before starting
   - [ ] Check ROM compatibility per game / topology; different supported variants may be valid
   - [ ] No automatic ROM distribution or sharing of writable save files
   - [ ] Lobby join / leave, readiness, explicit start and clean session teardown
2. Bidirectional Link Synchronization
   - [ ] Define session epoch, player ID, emulated timestamps, sequence numbers and link-event payloads
   - [ ] Synchronize link writes / clock decisions / transfer results using the Stage 2 causal ordering
   - [ ] Preserve each player's independent machine state and game progress; do not force all players' RAM or framebuffer to match
   - [ ] Establish session timing barriers and bounded lookahead; never advance past unresolved remote-dependent events
   - [ ] Implement a correctness-first conservative synchronization baseline that waits when required
   - [ ] Batch only events whose order and dependencies remain exact; do not require one network round trip per serial bit
   - [ ] Keep network elapsed time separate from emulated serial timing; never replace a late reply with invented data
   - [ ] Test byte-level batching against bit-level reference traces before enabling any such optimization
   - [ ] Detect stalled peers, stale epochs, duplicate messages, out-of-order application and divergent event histories
   - [ ] Abort / pause consistently on divergence instead of silently continuing incompatible sessions
   - [ ] Define reconnection baseline as a fresh session; live resume requires a separately validated coordinated snapshot design
3. LAN Connectivity
   - [ ] Windows network module with nonblocking transport and bounded message queues
   - [ ] Direct IPv4 address / configurable port connection and host approval
   - [ ] Explicit framing, partial send / receive handling, protocol validation and connection deadlines
   - [ ] Heartbeats, link progress reporting and session-wide pause on connection loss
   - [ ] Responsive UI during connect, wait, cancellation and disconnect
   - [ ] Two-PC cable and three- / four-PC adapter acceptance over an actual LAN
4. WAN Connectivity
   - [ ] Use the same validated link synchronization model over public networks
   - [ ] Direct endpoint mode for reachable hosts, with documented firewall / NAT requirements
   - [ ] Relay-backed room mode for participants unable to accept inbound connections
   - [ ] Minimal relay service, deployment instructions, room creation / join credentials and player limits
   - [ ] Authenticated encrypted WAN transport through a maintained networking / TLS implementation
   - [ ] Pin any added networking dependencies and document relay configuration and compatibility
   - [ ] Validate message sizes, participant identity, rate limits and bounded relay resource usage
   - [ ] Handle high RTT, jitter, temporary stalls and peer / coordinator / relay loss
   - [ ] Report waiting or reduced emulation speed honestly when network latency prevents real-time progress
   - [ ] Keep automatic NAT traversal / hole punching and public account / matchmaking services as optional follow-ups
5. Session UI and Lifecycle
   - [ ] Create / join LAN and WAN sessions, choose game profile and player slot, and show readiness
   - [ ] Display peer status, topology, connection RTT, emulation speed and link waiting time
   - [ ] Local input affects only the assigned instance; peers receive game serial traffic rather than remote keyboard ownership
   - [ ] Coordinate pause / resume and discard stale session traffic after reset or exit
   - [ ] Preserve independent local save ownership and existing save-failure recovery
   - [ ] Provide clear explanations for incompatible games, missing players and connection errors
6. Network Tests and Acceptance
   - [ ] Dedicated bounded `NetworkTest` for framing, lobby, link event ordering and failure handling
   - [ ] Compare local in-process and transported sessions using equivalent initial per-player states and input traces
   - [ ] Match serial event ordering / results and per-instance expected state; different players are not expected to have identical state
   - [ ] Inject latency, jitter, disconnects, invalid packets, duplicate messages and bounded-queue overflow
   - [ ] Measure at least 1,000 transport / link progress samples per declared network profile
   - [ ] Record low-latency LAN and representative 30 / 80 / 150 ms RTT test profiles with controlled jitter
   - [ ] Record actual network RTT, effective emulation speed, waiting time, bandwidth and topology / ROM results
   - [ ] Complete two-player and three- / four-player sessions on separate LAN PCs
   - [ ] Complete sessions across at least two independent Internet connections, including a three- or four-player relay session
   - [ ] At least 30 minutes of sustained gameplay for each declared LAN / WAN acceptance configuration
   - [ ] Network faults produce an explicit pause / termination without stale transfers or cross-player save writes
   - [ ] Debug / Release core, desktop, link and network suites pass
   - [ ] Publish tested network conditions and supported games; do not claim universal low-latency WAN compatibility

### Delivery Order

| Milestone | Work | Exit Condition |
| --- | --- | --- |
| N1 | Serializable link events and conservative synchronization | Transported synthetic sessions match the Stage 2 reference traces |
| N2 | Direct LAN sessions | Native two-player and adapter multiplayer pass on separate PCs |
| N3 | Delay / jitter testing and safe batching | Measured correctness and responsiveness under documented network profiles |
| N4 | WAN direct / relay connectivity and protection | Real Internet participants can establish supported sessions |
| N5 | Sustained LAN / WAN gameplay and regression | Acceptance records show supported games, player counts and network conditions |

WAN responsiveness is an engineering acceptance result to be measured, not a consequence of having working TCP connections. Preserve protocol correctness first; rollback or speculative execution may be evaluated later if required, with complete per-instance and adapter snapshot support.

### Stage Boundaries

| Stage | Execution Location | Shared Information | Completion Goal |
| --- | --- | --- | --- |
| Stage 2 | Multiple independent instances on one PC | Virtual cable / adapter events on a shared emulated timeline | Native local two-, three- and four-player link gameplay |
| Stage 3 | Independent player instances across PCs | Bidirectional timestamped link events and session coordination | Native multiplayer over LAN and WAN |
| Stage 4 | Players and viewers connected to the platform | Audio/video streams and platform participation | Streaming, viewing and platform-level game joining |

Planning baseline revised on 2026-11-12. All unchecked items are pending implementation and acceptance. Stages 2 and 3 implement the games' original multiplayer communication, not shared control of one emulated console.

## Stage 4: Live Streaming Platform & Game Joining

## Multi-System Foundation (2026-11-23)

- [x] Console-neutral core, metadata inspection, registry and GB adapter; frontend uses dynamic video/frame rate/audio/input/save contracts.
- [x] Player-specific save directory support, including independent GB battery RAM and RTC.
- [x] Concept-map dark library and game layouts with existing save-failure recovery.
- [x] Console-neutral peer session, versioned wire codec, synchronization interface and bounded in-process transport.
- [x] Headless architecture regression and a second test-only console injected through the full desktop frontend.
- [x] Real NES/FC core (completed in the 2026-12-06 integration below).
- [ ] Machine-specific synchronization protocols, GB event-boundary scheduler/cable/adapter, room UI and LAN/WAN sockets.

See [architecture](docs/architecture.md) for extension points and remaining implementation boundaries. This foundation does not complete Stage 2 or Stage 3 multiplayer acceptance.

## FC / NES Integration (2026-12-06)

- [x] Register a real FC/NES core through the existing factory and core contracts; reuse the desktop game view and keep the GB instruction implementation unchanged.
- [x] Vendor the MIT binjnes core subset at a fixed revision, with isolated C bridge and documented integration patches.
- [x] Validate iNES / supported NES 2.0 headers, mapper and storage bounds; expose mappers 0, 1, 2, 3, 4, 7 and 23.
- [x] Connect 256×240 video, regional frame pacing, PCM, two controller ports and independent battery-save profiles.
- [x] Add original synthetic ROM coverage and a pinned, SHA-256-verified public accuracy-ROM acquisition script.
- [ ] Record commercial Contra variant compatibility with an actual user-supplied ROM and gameplay acceptance.
- [ ] Player 2 desktop key/gamepad bindings, deterministic NES network input synchronization and complete snapshot/rollback support.

See [FC/NES usage](docs/nes.md) for file formats, scope, public test inputs and build commands. Test results must be recorded from actual runs; the integration does not complete Stage 2 or Stage 3 multiplayer acceptance.

## Per-Console Workspaces and Resource Layout (2026-12-06)

- [x] Move the complete GB library from `assests/roms/` to `assests/gameboy/`, retaining test subdirectories and ignored battery/RTC files; verify every original file by size and SHA-256.
- [x] Add `assests/nes/` with the original PixelLink NES demo and resource notes; keep optional public accuracy fixtures under ignored `out/`.
- [x] Preserve independent browse/run state for Game Boy and FC/NES workspaces, pause inactive machines and restore only switch-induced pauses.
- [x] Save all workspaces before shutdown and retain every instance if a save fails.
- [x] Expose separate GB/NES roots and console selection; keep `--rom-dir` as a GB compatibility alias.
- [x] Record each application run under project-root `log/`, with levels, startup/shutdown, elapsed time and configurable `SPDLOG_LEVEL`; retain application history separately from build-directory test-log retention.

- [x] Add independent `LoggingTest` coverage for Unicode paths, distinct run files, retained history, level filtering, lifecycle/timing/exit codes, failures and previous-logger restoration.
- [x] Extend `DesktopTest` with dual-workspace machine/navigation retention, pause/audio semantics, format isolation, pending-switch protection and all-console save-failure recovery.

Migration audit is a local build artifact at `out/asset-migration-2026-12-06.json`. Its original-file hashes include existing ignored saves; `assests/conceptmap/` stays unchanged.

### Validation Record (2026-12-06)

- MSVC x64 Debug and Release builds passed for the application and all test executables.
- Release: all six selected CTest suites passed (54.68 s); after the cross-console import fix, `DesktopTest` passed again (13.09 s).
- Debug: the same six suites passed (154.56 s), including 36 public NES accuracy ROMs and all 211 GB cases (40 Mooneye and 12 Blargg hardware ROMs included).
- Desktop regression covers retained GB/NES instances, cross-console import visibility, input/audio/pause transitions, and save-failure recovery for either console. Generated NES and workspace screenshots were visually checked.
- The actual application run created a project-root log with console selection, normal shutdown, exit code 0 and a 31.517 s duration. Further manual window interaction was stopped with Esc; no commercial Contra gameplay or real-device audio acceptance is claimed.
- All 65 migrated GB files matched the original size and SHA-256, including the pre-existing ignored save. The optional NES accuracy download also passed checksum verification.
