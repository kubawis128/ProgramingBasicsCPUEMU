#include <stdio.h>
#include "cpu.h"
#include "debbuger.h"
#include "assembler.h"
#include "framebuffer.h"
#include "samples.h"

#include <string.h>
#include <ctype.h>
#include <SDL2/SDL.h>

void hexdump(void *ptr, size_t size);

static const Sample *find_sample(const char *name)
{
    for (size_t i = 0; i < SAMPLE_COUNT; i++)
    {
        if (!strcmp(SAMPLES[i].name, name))
            return &SAMPLES[i];
    }
    return NULL;
}

static void list_samples(void)
{
    printf("Available samples (usage: ./out/main [name]):\n  ");
    for (size_t i = 0; i < SAMPLE_COUNT; i++)
    {
        printf("%s ", SAMPLES[i].name);
    }
    printf("\n");
}

/* Copy the program into the ROM area (pc starts at 0) and its optional data blob */
static void load_sample(CPU *cpu, const Sample *s)
{
    memcpy(cpu->program, s->code, s->code_len);
    if (s->data)
    {
        memcpy(cpu->program + s->data_addr, s->data, s->data_len);
    }
}

int main(int argc, char **argv)
{
    const Sample *sample = &SAMPLES[DEFAULT_SAMPLE];
    if (argc > 1)
    {
        if (!strcmp(argv[1], "list"))
        {
            list_samples();
            return 0;
        }
        sample = find_sample(argv[1]);
        if (!sample)
        {
            fprintf(stderr, "Unknown sample '%s'\n", argv[1]);
            list_samples();
            return 1;
        }
    }
    printf("Running sample: %s\n", sample->name);

    if (!init_window())
    {
        return 1;
    }

    CPU cpu;
    init(&cpu);
    load_sample(&cpu, sample);
    printf("Loaded %zu bytes of code", sample->code_len);
    if (sample->data)
    {
        printf(" + %zu bytes of data at 0x%X", sample->data_len, sample->data_addr);
    }
    printf("\n");

    /* INT (step() == 2) blits the framebuffer, so the animation updates live */
    for (;;)
    {
        int ret;
        while ((ret = step(&cpu)) != 1)
        {
            if (ret == 2)
            {
                blit(cpu.vram);
                if (sample->frame_ms)
                {
                    SDL_Delay(sample->frame_ms);
                }
                if (!poll_events())
                {
                    printf("Interrupted by the user\n");
                    return 0;
                }
            }
        }

        if (!sample->loop)
        {
            break;
        }

        /* Animated sample finished its frame counter: replay forever.
         * Re-init also resets the self-modified immediates to their originals. */
        init(&cpu);
        load_sample(&cpu, sample);
    }

    /* Static program finished, keep the last frame on screen until ESC */
    blit(cpu.vram);
    while (poll_events())
    {
        SDL_Delay(16);
    }
    return 0;
}

void hexdump(void *ptr, size_t size)
{
    if (ptr == NULL || size == 0)
    {
        return;
    }
    const unsigned char *data = (const unsigned char *)ptr;
    for (size_t i = 0; i < size; i += 16)
    {
        printf("%08zx  ", i);
        for (size_t j = 0; j < 16; j++)
        {
            if (i + j < size)
            {
                printf("%02x ", data[i + j]);
            }
            else
            {
                printf("   ");
            }
            if (j == 7)
            {
                printf(" ");
            }
        }
        printf(" |");
        for (size_t j = 0; j < 16 && (i + j) < size; j++)
        {
            unsigned char c = data[i + j];
            printf("%c", isprint(c) ? c : '.');
        }
        printf("|\n");
    }
}
