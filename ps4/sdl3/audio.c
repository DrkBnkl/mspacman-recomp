/* SDL 3 auf der PS4: Ton ueber sceAudioOut, 48 kHz, 16 Bit, Stereo. Ersetzt src/audio/dummy/SDL_dummyaudio.c. */
#include "SDL_internal.h"
#include "../SDL_sysaudio.h"

int sceAudioOutInit(void);
int sceAudioOutOpen(int user, int type, int index, unsigned length, unsigned rate, unsigned format);
int sceAudioOutOutput(int handle, const void *samples);
int sceAudioOutClose(int handle);
void ps4_kit_set_thread_priority(int priority);
enum { USER_SYSTEM = 0xff, PORT_MAIN = 0, FORMAT_S16_STEREO = 1, GRAIN = 256 };

struct SDL_PrivateAudioData
{
    int port;
    int next; /* die Ausgabe liest den Puffer noch, waehrend der naechste entsteht */
    Uint8 buffer[3][GRAIN * 4];
};

static bool PS4AUDIO_OpenDevice(SDL_AudioDevice *device)
{
    struct SDL_PrivateAudioData *h;
    device->spec.format = SDL_AUDIO_S16LE;
    device->spec.channels = 2;
    device->spec.freq = 48000;
    device->sample_frames = GRAIN;
    SDL_UpdatedAudioDeviceFormat(device);
    h = (struct SDL_PrivateAudioData *)SDL_aligned_alloc(64, sizeof(*h));
    if (!h) {
        return false;
    }
    SDL_zerop(h);
    device->hidden = h;
    h->port = sceAudioOutOpen(USER_SYSTEM, PORT_MAIN, 0, GRAIN, 48000, FORMAT_S16_STEREO);
    if (h->port < 0) {
        return SDL_SetError("sceAudioOutOpen: 0x%08x", (unsigned)h->port);
    }
    return true;
}
static void PS4AUDIO_CloseDevice(SDL_AudioDevice *device)
{
    if (device->hidden) {
        if (device->hidden->port >= 0) {
            sceAudioOutOutput(device->hidden->port, NULL); /* wartet auf das letzte Stueck */
            sceAudioOutClose(device->hidden->port);
        }
        SDL_aligned_free(device->hidden);
        device->hidden = NULL;
    }
}
static void PS4AUDIO_ThreadInit(SDL_AudioDevice *device)
{
    ps4_kit_set_thread_priority(300); /* 256 zuerst, 767 zuletzt, ueblich 700 */
}
/* Wartet, bis das vorige Stueck laeuft, und gibt so den Takt vor. */
static bool PS4AUDIO_PlayDevice(SDL_AudioDevice *device, const Uint8 *buffer, int buflen)
{
    return sceAudioOutOutput(device->hidden->port, buffer) >= 0;
}
static Uint8 *PS4AUDIO_GetDeviceBuf(SDL_AudioDevice *device, int *buffer_size)
{
    struct SDL_PrivateAudioData *h = device->hidden;
    h->next = (h->next + 1) % (int)SDL_arraysize(h->buffer);
    return h->buffer[h->next];
}
static bool PS4AUDIO_Init(SDL_AudioDriverImpl *impl)
{
    sceAudioOutInit(); /* ein Fehler heisst nur: schon geschehen */
    impl->OpenDevice = PS4AUDIO_OpenDevice;
    impl->CloseDevice = PS4AUDIO_CloseDevice;
    impl->ThreadInit = PS4AUDIO_ThreadInit;
    impl->PlayDevice = PS4AUDIO_PlayDevice;
    impl->GetDeviceBuf = PS4AUDIO_GetDeviceBuf;
    impl->OnlyHasDefaultPlaybackDevice = true;
    return true;
}
AudioBootStrap DUMMYAUDIO_bootstrap = { "ps4", "PS4 (sceAudioOut)", PS4AUDIO_Init, false, false };
