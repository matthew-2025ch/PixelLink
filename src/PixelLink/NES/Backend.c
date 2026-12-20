#include "Backend.h"

#include <stdlib.h>
#include <string.h>

#include "emulator.h"

struct PLNESBackend { Emulator* emulator; uint8_t buttons[2]; };

// NES 2.0 mapper 23/submapper 3 is VRC2b, whose $6000-$6FFF
// protection interface is one shared bit rather than a WRAM bank.
static uint8_t vrc2b_read(Emulator* e, uint16_t address) {
    if (address < 0x7000) return (uint8_t)((e->s.c.open_bus & 0xFEu) | (e->s.c.prg_ram[0] & 1u));
    return e->s.c.open_bus;
}
static void vrc2b_write(Emulator* e, uint16_t address, uint8_t value) {
    if (address < 0x7000) e->s.c.prg_ram[0] = value & 1u;
}
static uint8_t absent_ram_read(Emulator* e, uint16_t address) { (void)address; return e->s.c.open_bus; }
static void absent_ram_write(Emulator* e, uint16_t address, uint8_t value) { (void)e; (void)address; (void)value; }

static void read_inputs(SystemInput* input, void* data, bool strobe) {
    (void)strobe;
    const PLNESBackend* backend = data;
    memset(input, 0, sizeof(*input));
    for (unsigned port = 0; port < 2; ++port) {
        const uint8_t keys = backend->buttons[port];
        input->port[port].type = CONTROLLER_JOYPAD;
        JoypadInput* pad = &input->port[port].joyp;
        pad->A = (keys & 1) != 0; pad->B = (keys & 2) != 0;
        pad->select = (keys & 4) != 0; pad->start = (keys & 8) != 0;
        pad->up = (keys & 16) != 0; pad->down = (keys & 32) != 0;
        pad->left = (keys & 64) != 0; pad->right = (keys & 128) != 0;
    }
}

PLNESBackend* pl_nes_create(const PLNESConfig* config) {
    PLNESBackend* result = calloc(1, sizeof(*result));
    if (!result) return NULL;
    CartInfo cart = {0};
    cart.prg_data = (uint8_t*)config->prg; cart.chr_data = (uint8_t*)config->chr;
    cart.mapper = config->mapper; cart.submapper = config->submapper;
    cart.prg8k_banks = (uint16_t)(config->prg_bytes >> 13);
    cart.prg16k_banks = (uint16_t)(config->prg_bytes >> 14);
    cart.prg32k_banks = (uint16_t)(config->prg_bytes >> 15);
    const uint32_t chr_bytes = config->chr_bytes ? config->chr_bytes : config->chr_ram_bytes;
    cart.chr1k_banks = (uint16_t)(chr_bytes >> 10); cart.chr2k_banks = (uint16_t)(chr_bytes >> 11);
    cart.chr4k_banks = (uint16_t)(chr_bytes >> 12); cart.chr8k_banks = (uint16_t)(chr_bytes >> 13);
    cart.prgram_bytes = config->prg_ram_bytes;
    cart.prgram512b_banks = (uint16_t)(config->prg_ram_bytes >> 9);
    cart.prgram8k_banks = (uint16_t)(config->prg_ram_bytes >> 13);
    cart.has_bat_ram = config->battery != 0;
    cart.mirror = config->four_screen ? MIRROR_FOUR_SCREEN : config->vertical_mirroring ? MIRROR_VERTICAL : MIRROR_HORIZONTAL;
    cart.system = config->region == 1 ? SYSTEM_PAL : config->region == 2 ? SYSTEM_DENDY : SYSTEM_NTSC;
    EmulatorInit init = {0};
    init.audio_frequency = config->sample_rate; init.audio_frames = 4096; init.ram_init = RAM_INIT_FCEUX;
    result->emulator = emulator_new_from_cart(&init, &cart);
    if (!result->emulator) { free(result); return NULL; }
    if (config->mapper == 23 && config->submapper == 3) {
        result->emulator->mapper_prg_ram_read = vrc2b_read;
        result->emulator->mapper_prg_ram_write = vrc2b_write;
    } else if (config->prg_ram_bytes == 0) {
        result->emulator->mapper_prg_ram_read = absent_ram_read;
        result->emulator->mapper_prg_ram_write = absent_ram_write;
    }
    if (config->trainer) memcpy(result->emulator->s.c.prg_ram + 0x1000, config->trainer, 512);
    emulator_set_joypad_callback(result->emulator, read_inputs, result);
    return result;
}
void pl_nes_destroy(PLNESBackend* backend) {
    if (backend) { emulator_delete(backend->emulator); free(backend); }
}
int pl_nes_run_frame(PLNESBackend* backend, float* mono, size_t capacity, size_t* frames) {
    Emulator* e = backend->emulator;
    const Ticks limit = emulator_get_ticks(e) + 2ull * e->master_ticks_per_frame;
    *frames = 0;
    for (;;) {
        const EmulatorEvent event = emulator_run_until(e, limit);
        AudioBuffer* audio = emulator_get_audio_buffer(e);
        const size_t count = audio_buffer_get_frames(audio);
        if (*frames + count > capacity) return 0;
        memcpy(mono + *frames, audio->data, count * sizeof(float));
        *frames += count; audio->position = audio->data;
        if (event & (EMULATOR_EVENT_INVALID_OPCODE | EMULATOR_EVENT_BREAKPOINT)) return 0;
        if (event & EMULATOR_EVENT_NEW_FRAME) return 1;
        if (event & EMULATOR_EVENT_UNTIL_TICKS) return 0;
    }
}
void pl_nes_video(PLNESBackend* backend, uint32_t* argb) {
    emulator_convert_frame_buffer(backend->emulator, argb);
    for (size_t i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) {
        const uint32_t pixel = argb[i];
        argb[i] = (pixel & 0xFF00FF00u) | ((pixel & 255u) << 16) | ((pixel >> 16) & 255u);
    }
}
void pl_nes_input(PLNESBackend* backend, unsigned port, uint8_t buttons) { if (port < 2) backend->buttons[port] = buttons; }
void pl_nes_audio(PLNESBackend* backend, int sample_rate) {
    AudioBuffer* audio = emulator_get_audio_buffer(backend->emulator);
    audio->frequency = (uint32_t)sample_rate; audio->freq_counter = 0; audio->position = audio->data;
}
uint8_t pl_nes_peek(const PLNESBackend* backend, uint16_t address) {
    const Emulator* e = backend->emulator;
    if (address < 0x2000) return e->s.c.ram[address & 0x7FF];
    if (address >= 0x6000 && address < 0x8000) return e->prg_ram_map[address & 0x1FFF];
    if (address >= 0x8000) return e->prg_rom_map[(address - 0x8000) >> 13][address & 0x1FFF];
    return 0; // Diagnostics deliberately do not read side-effectful device registers.
}
size_t pl_nes_save_size(const PLNESBackend* backend) { return backend->emulator->ci.has_bat_ram ? backend->emulator->ci.prgram_bytes : 0; }
void pl_nes_read_save(PLNESBackend* backend, const uint8_t* data) { memcpy(backend->emulator->s.c.prg_ram, data, pl_nes_save_size(backend)); }
void pl_nes_write_save(const PLNESBackend* backend, uint8_t* data) { memcpy(data, backend->emulator->s.c.prg_ram, pl_nes_save_size(backend)); }
