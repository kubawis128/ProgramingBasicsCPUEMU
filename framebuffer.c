#include "framebuffer.h"
#include <SDL2/SDL.h>
#include <stdio.h>

#define WINDOW_SCALE 4

static SDL_Window   *window   = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture  *texture  = NULL;

/* Intermediate ARGB8888 pixel buffer uploaded to the streaming texture */
static uint32_t argb_buffer[FB_SIZE];

/* Standard 256-color IBM VGA Mode 13h palette in 0xAARRGGBB format */
static const uint32_t vga_palette[256] = {
    /* 0-15: Standard 16 CGA/EGA colors */
    0xFF000000, 0xFF0000AA, 0xFF00AA00, 0xFF00AAAA, 0xFFAA0000, 0xFFAA00AA, 0xFFAA5500, 0xFFAAAAAA,
    0xFF555555, 0xFF5555FF, 0xFF55FF55, 0xFF55FFFF, 0xFFFF5555, 0xFFFF55FF, 0xFFFFFF55, 0xFFFFFFFF,

    /* 16-31: 16-step grayscale ramp */
    0xFF000000, 0xFF141414, 0xFF202020, 0xFF2C2C2C, 0xFF383838, 0xFF454545, 0xFF515151, 0xFF616161,
    0xFF717171, 0xFF828282, 0xFF929292, 0xFFA2A2A2, 0xFFB6B6B6, 0xFFCBCBCB, 0xFFE3E3E3, 0xFFFFFFFF,

    /* 32-55: High intensity, full saturation (24 hues) */
    0xFF0000FF, 0xFF4100FF, 0xFF7D00FF, 0xFFBE00FF, 0xFFFF00FF, 0xFFFF00BE, 0xFFFF007D, 0xFFFF0041,
    0xFFFF0000, 0xFFFF4100, 0xFFFF7D00, 0xFFFFBE00, 0xFFFFFF00, 0xFFBEFF00, 0xFF7DFF00, 0xFF41FF00,
    0xFF00FF00, 0xFF00FF41, 0xFF00FF7D, 0xFF00FFBE, 0xFF00FFFF, 0xFF00BEFF, 0xFF007DFF, 0xFF0041FF,

    /* 56-79: High intensity, medium saturation (24 hues) */
    0xFF7D7DFF, 0xFF9E7DFF, 0xFFBE7DFF, 0xFFDF7DFF, 0xFFFF7DFF, 0xFFFF7DDF, 0xFFFF7DBE, 0xFFFF7D9E,
    0xFFFF7D7D, 0xFFFF9E7D, 0xFFFFBE7D, 0xFFFFDF7D, 0xFFFFFF7D, 0xFFDFFF7D, 0xFFBEFF7D, 0xFF9EFF7D,
    0xFF7DFF7D, 0xFF7DFF9E, 0xFF7DFFBE, 0xFF7DFFDF, 0xFF7DFFFF, 0xFF7DDFFF, 0xFF7DBEFF, 0xFF7D9EFF,

    /* 80-103: High intensity, low saturation (24 hues) */
    0xFFB6B6FF, 0xFFC7B6FF, 0xFFDBB6FF, 0xFFEBB6FF, 0xFFFFB6FF, 0xFFFFB6EB, 0xFFFFB6DB, 0xFFFFB6C7,
    0xFFFFB6B6, 0xFFFFC7B6, 0xFFFFDBB6, 0xFFFFEBB6, 0xFFFFFFB6, 0xFFEBFFB6, 0xFFDBFFB6, 0xFFC7FFB6,
    0xFFB6FFB6, 0xFFB6FFC7, 0xFFB6FFDB, 0xFFB6FFEB, 0xFFB6FFFF, 0xFFB6EBFF, 0xFFB6DBFF, 0xFFB6C7FF,

    /* 104-127: Medium intensity, full saturation (24 hues) */
    0xFF000071, 0xFF1C0071, 0xFF380071, 0xFF550071, 0xFF710071, 0xFF710055, 0xFF710038, 0xFF71001C,
    0xFF710000, 0xFF711C00, 0xFF713800, 0xFF715500, 0xFF717100, 0xFF557100, 0xFF387100, 0xFF1C7100,
    0xFF007100, 0xFF00711C, 0xFF007138, 0xFF007155, 0xFF007171, 0xFF005571, 0xFF003871, 0xFF001C71,

    /* 128-151: Medium intensity, medium saturation (24 hues) */
    0xFF383871, 0xFF453871, 0xFF553871, 0xFF613871, 0xFF713871, 0xFF713861, 0xFF713855, 0xFF713845,
    0xFF713838, 0xFF714538, 0xFF715538, 0xFF716138, 0xFF717138, 0xFF617138, 0xFF557138, 0xFF457138,
    0xFF387138, 0xFF387145, 0xFF387155, 0xFF387161, 0xFF387171, 0xFF386171, 0xFF385571, 0xFF384571,

    /* 152-175: Medium intensity, low saturation (24 hues) */
    0xFF515171, 0xFF595171, 0xFF615171, 0xFF695171, 0xFF715171, 0xFF715169, 0xFF715161, 0xFF715159,
    0xFF715151, 0xFF715951, 0xFF716151, 0xFF716951, 0xFF717151, 0xFF697151, 0xFF617151, 0xFF597151,
    0xFF517151, 0xFF517159, 0xFF517161, 0xFF517169, 0xFF517171, 0xFF516971, 0xFF516171, 0xFF515971,

    /* 176-199: Low intensity, full saturation (24 hues) */
    0xFF000041, 0xFF100041, 0xFF200041, 0xFF300041, 0xFF410041, 0xFF410030, 0xFF410020, 0xFF410010,
    0xFF410000, 0xFF411000, 0xFF412000, 0xFF413000, 0xFF414100, 0xFF304100, 0xFF204100, 0xFF104100,
    0xFF004100, 0xFF004110, 0xFF004120, 0xFF004130, 0xFF004141, 0xFF003041, 0xFF002041, 0xFF001041,

    /* 200-223: Low intensity, medium saturation (24 hues) */
    0xFF202041, 0xFF282041, 0xFF302041, 0xFF382041, 0xFF412041, 0xFF412038, 0xFF412030, 0xFF412028,
    0xFF412020, 0xFF412820, 0xFF413020, 0xFF413820, 0xFF414120, 0xFF384120, 0xFF304120, 0xFF284120,
    0xFF204120, 0xFF204128, 0xFF204130, 0xFF204138, 0xFF204141, 0xFF203841, 0xFF203041, 0xFF202841,

    /* 224-247: Low intensity, low saturation (24 hues) */
    0xFF2C2C41, 0xFF302C41, 0xFF342C41, 0xFF3C2C41, 0xFF412C41, 0xFF412C3C, 0xFF412C34, 0xFF412C30,
    0xFF412C2C, 0xFF41302C, 0xFF41342C, 0xFF413C2C, 0xFF41412C, 0xFF3C412C, 0xFF34412C, 0xFF30412C,
    0xFF2C412C, 0xFF2C4130, 0xFF2C4134, 0xFF2C413C, 0xFF2C4141, 0xFF2C3C41, 0xFF2C3441, 0xFF2C3041,

    /* 248-255: Reserved / Black */
    0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000
};

bool init_window(void) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }

    /* Enforce nearest-neighbor scaling so pixels stay sharp */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    window = SDL_CreateWindow(
        "VGA 256x256 Framebuffer",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        FB_WIDTH * WINDOW_SCALE,
        FB_HEIGHT * WINDOW_SCALE,
        SDL_WINDOW_SHOWN
    );
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        close_window();
        return false;
    }

    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        /* Fall back to software renderer if hardware acceleration is unavailable */
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        close_window();
        return false;
    }

    SDL_RenderSetLogicalSize(renderer, FB_WIDTH, FB_HEIGHT);

    texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        FB_WIDTH,
        FB_HEIGHT
    );
    if (!texture) {
        fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        close_window();
        return false;
    }

    return true;
}

void blit(const uint8_t *framebuffer) {
    if (!framebuffer || !renderer || !texture) {
        return;
    }

    /* Map each 8-bit VGA palette index to its 32-bit ARGB color */
    for (int i = 0; i < FB_SIZE; ++i) {
        argb_buffer[i] = vga_palette[framebuffer[i]];
    }

    SDL_UpdateTexture(texture, NULL, argb_buffer, FB_WIDTH * (int)sizeof(uint32_t));
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}

bool poll_events(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            return false;
        }
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
            return false;
        }
    }
    return true;
}

void close_window(void) {
    if (texture) {
        SDL_DestroyTexture(texture);
        texture = NULL;
    }
    if (renderer) {
        SDL_DestroyRenderer(renderer);
        renderer = NULL;
    }
    if (window) {
        SDL_DestroyWindow(window);
        window = NULL;
    }
    SDL_Quit();
}