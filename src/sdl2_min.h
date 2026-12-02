#ifndef CLOUDOPS_SDL2_MIN_H
#define CLOUDOPS_SDL2_MIN_H

/* Minimal SDL2 ABI declarations used by Ninja SRE.
 * This keeps the project buildable in tiny environments that have the SDL2
 * runtime but not the development headers. The SDL2 ABI is stable across 2.x.
 */
#include <stdint.h>

typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef int32_t Sint32;
typedef Sint32 SDL_Keycode;
typedef int SDL_Scancode;
typedef Uint32 SDL_AudioDeviceID;
typedef Uint16 SDL_AudioFormat;

typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture SDL_Texture;

typedef struct SDL_Rect {
    int x, y, w, h;
} SDL_Rect;

typedef struct SDL_Keysym {
    SDL_Scancode scancode;
    SDL_Keycode sym;
    Uint16 mod;
    Uint32 unused;
} SDL_Keysym;

typedef struct SDL_KeyboardEvent {
    Uint32 type;
    Uint32 timestamp;
    Uint32 windowID;
    Uint8 state;
    Uint8 repeat;
    Uint8 padding2;
    Uint8 padding3;
    SDL_Keysym keysym;
} SDL_KeyboardEvent;

typedef struct SDL_TextInputEvent {
    Uint32 type;
    Uint32 timestamp;
    Uint32 windowID;
    char text[32];
} SDL_TextInputEvent;

typedef union SDL_Event {
    Uint32 type;
    SDL_KeyboardEvent key;
    SDL_TextInputEvent text;
    Uint8 padding[56];
} SDL_Event;

typedef struct SDL_AudioSpec {
    int freq;
    SDL_AudioFormat format;
    Uint8 channels;
    Uint8 silence;
    Uint16 samples;
    Uint16 padding;
    Uint32 size;
    void (*callback)(void *userdata, Uint8 *stream, int len);
    void *userdata;
} SDL_AudioSpec;

#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_EVENTS 0x00004000u

#define SDL_WINDOWPOS_CENTERED 0x2FFF0000u
#define SDL_WINDOW_SHOWN 0x00000004u
#define SDL_WINDOW_ALLOW_HIGHDPI 0x00002000u

#define SDL_RENDERER_SOFTWARE 0x00000001u
#define SDL_TEXTUREACCESS_STREAMING 1

#define SDL_PIXELTYPE_PACKED32 6
#define SDL_PACKEDORDER_ARGB 3
#define SDL_PACKEDLAYOUT_8888 6
#define SDL_DEFINE_PIXELFORMAT(type, order, layout, bits, bytes)                                   \
    ((Uint32)((1u << 28) | ((type) << 24) | ((order) << 20) | ((layout) << 16) | ((bits) << 8) |(bytes)))
#define SDL_PIXELFORMAT_ARGB8888 SDL_DEFINE_PIXELFORMAT(SDL_PIXELTYPE_PACKED32, SDL_PACKEDORDER_ARGB, SDL_PACKEDLAYOUT_8888, 32, 4)

#define SDL_QUIT 0x100u
#define SDL_KEYDOWN 0x300u
#define SDL_TEXTINPUT 0x303u

#define SDLK_SCANCODE_MASK (1u << 30)
#define SDL_SCANCODE_F1 58
#define SDL_SCANCODE_F5 62
#define SDL_SCANCODE_F9 66
#define SDL_SCANCODE_RIGHT 79
#define SDL_SCANCODE_LEFT 80
#define SDL_SCANCODE_DOWN 81
#define SDL_SCANCODE_UP 82
#define SDL_SCANCODE_KP_ENTER 88
#define SDLK_F1 ((SDL_Keycode)(SDL_SCANCODE_F1 | SDLK_SCANCODE_MASK))
#define SDLK_F5 ((SDL_Keycode)(SDL_SCANCODE_F5 | SDLK_SCANCODE_MASK))
#define SDLK_F9 ((SDL_Keycode)(SDL_SCANCODE_F9 | SDLK_SCANCODE_MASK))
#define SDLK_DOWN ((SDL_Keycode)(SDL_SCANCODE_DOWN | SDLK_SCANCODE_MASK))
#define SDLK_RIGHT ((SDL_Keycode)(SDL_SCANCODE_RIGHT | SDLK_SCANCODE_MASK))
#define SDLK_LEFT ((SDL_Keycode)(SDL_SCANCODE_LEFT | SDLK_SCANCODE_MASK))
#define SDLK_UP ((SDL_Keycode)(SDL_SCANCODE_UP | SDLK_SCANCODE_MASK))
#define SDLK_KP_ENTER ((SDL_Keycode)(SDL_SCANCODE_KP_ENTER | SDLK_SCANCODE_MASK))
#define SDLK_BACKSPACE 8
#define SDLK_TAB 9
#define SDLK_RETURN 13
#define SDLK_ESCAPE 27

#define KMOD_LCTRL 0x0040u
#define KMOD_RCTRL 0x0080u
#define KMOD_CTRL (KMOD_LCTRL | KMOD_RCTRL)

#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define AUDIO_S16SYS 0x9010u
#else
#define AUDIO_S16SYS 0x8010u
#endif

int SDL_Init(Uint32 flags);
int SDL_InitSubSystem(Uint32 flags);
void SDL_Quit(void);
const char *SDL_GetError(void);
const char *SDL_GetCurrentVideoDriver(void);
int SDL_SetHint(const char *name, const char *value);
SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags);
void SDL_DestroyWindow(SDL_Window *window);
void SDL_SetWindowSize(SDL_Window *window, int w, int h);
void SDL_GetWindowSize(SDL_Window *window, int *w, int *h);
SDL_Renderer *SDL_CreateRenderer(SDL_Window *window, int index, Uint32 flags);
void SDL_DestroyRenderer(SDL_Renderer *renderer);
int SDL_GetRendererOutputSize(SDL_Renderer *renderer, int *w, int *h);
int SDL_RenderSetLogicalSize(SDL_Renderer *renderer, int w, int h);
SDL_Texture *SDL_CreateTexture(SDL_Renderer *renderer, Uint32 format, int access, int w, int h);
void SDL_DestroyTexture(SDL_Texture *texture);
int SDL_UpdateTexture(SDL_Texture *texture, const SDL_Rect *rect, const void *pixels, int pitch);
int SDL_RenderClear(SDL_Renderer *renderer);
int SDL_RenderCopy(SDL_Renderer *renderer,
                   SDL_Texture *texture,
                   const SDL_Rect *src,
                   const SDL_Rect *dst);
void SDL_RenderPresent(SDL_Renderer *renderer);
int SDL_PollEvent(SDL_Event *event);
void SDL_StartTextInput(void);
void SDL_StopTextInput(void);
void SDL_Delay(Uint32 ms);

SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device,
                                      int iscapture,
                                      const SDL_AudioSpec *desired,
                                      SDL_AudioSpec *obtained,
                                      int allowed_changes);
void SDL_CloseAudioDevice(SDL_AudioDeviceID dev);
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on);
int SDL_QueueAudio(SDL_AudioDeviceID dev, const void *data, Uint32 len);
Uint32 SDL_GetQueuedAudioSize(SDL_AudioDeviceID dev);
void SDL_ClearQueuedAudio(SDL_AudioDeviceID dev);

#endif
