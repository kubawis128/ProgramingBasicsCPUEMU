#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdbool.h>
#include <stdint.h>

#define FB_WIDTH  255
#define FB_HEIGHT 255
#define FB_SIZE   (FB_WIDTH * FB_HEIGHT)

/**
 * Initializes SDL2 and creates a window displaying a 256x256 logical canvas
 * (scaled 4x to 1024x1024 with nearest-neighbor filtering for crisp pixels).
 * Returns true on success, false on failure.
 */
bool init_window(void);

/**
 * Converts a 256x256 array of 8-bit VGA palette indices into ARGB8888 pixels
 * and renders the updated frame to the SDL window.
 */
void blit(const uint8_t *framebuffer);

bool poll_events(void);

void close_window(void);


#endif