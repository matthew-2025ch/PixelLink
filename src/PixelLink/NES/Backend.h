#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
typedef struct PLNESBackend PLNESBackend;
typedef struct PLNESConfig {
    const uint8_t* prg;
    const uint8_t* chr;
    const uint8_t* trainer;
    uint32_t prg_bytes, chr_bytes, prg_ram_bytes, chr_ram_bytes;
    uint16_t mapper;
    uint8_t submapper, region, vertical_mirroring, four_screen, battery;
    int sample_rate;
} PLNESConfig;

PLNESBackend* pl_nes_create(const PLNESConfig* config);
void pl_nes_destroy(PLNESBackend* backend);
int pl_nes_run_frame(PLNESBackend* backend, float* mono, size_t capacity, size_t* frames);
void pl_nes_video(PLNESBackend* backend, uint32_t* argb);
void pl_nes_input(PLNESBackend* backend, unsigned port, uint8_t buttons);
void pl_nes_audio(PLNESBackend* backend, int sample_rate);
uint8_t pl_nes_peek(const PLNESBackend* backend, uint16_t address);
size_t pl_nes_save_size(const PLNESBackend* backend);
void pl_nes_read_save(PLNESBackend* backend, const uint8_t* data);
void pl_nes_write_save(const PLNESBackend* backend, uint8_t* data);
#ifdef __cplusplus
}
#endif
