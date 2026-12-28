/*
 * Wingcase: the headless runner without the picture and the sound (linked with --wrap): the rules play as in the game, some hundred
 * times quicker. The story test plays whole games with it.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include <stdint.h>
#include <string.h>
void __wrap_ppu_render(uint16_t *fb);
void __wrap_apu_render(int16_t *out, int frames);
void __wrap_ppu_render(uint16_t *fb) { (void)fb; }
void __wrap_apu_render(int16_t *out, int frames) { memset(out, 0, (size_t)frames * 2 * sizeof *out); }
