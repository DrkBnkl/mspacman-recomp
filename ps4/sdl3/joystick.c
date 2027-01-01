/* SDL 3 auf der PS4: die Controller der angemeldeten Benutzer (hoechstens vier) ueber libScePad. Der Druck auf das
   Touchpad ist die Back-Taste. Ersetzt src/joystick/dummy/SDL_sysjoystick.c. */
#include "SDL_internal.h"
#include "../SDL_sysjoystick.h"
#include "../SDL_joystick_c.h"
#include "../usb_ids.h"

#include <orbis/Pad.h>

int sceUserServiceInitialize(void *);
int sceUserServiceGetInitialUser(int *user);
int sceUserServiceGetLoginUserIdList(int users[4]);
enum { MAX_PADS = 4, NO_USER = -1, INTERCEPTED = (int)0x80000000 }; /* das Systemmenue hat den Controller */

static struct Pad
{
    int user, handle; /* handle < 0: frei */
    SDL_JoystickID id;
    int player;
} pads[MAX_PADS];
static Uint64 next_look;

static const Uint32 buttons[] = {
    ORBIS_PAD_BUTTON_CROSS, ORBIS_PAD_BUTTON_CIRCLE, ORBIS_PAD_BUTTON_SQUARE, ORBIS_PAD_BUTTON_TRIANGLE,
    ORBIS_PAD_BUTTON_TOUCH_PAD, ORBIS_PAD_BUTTON_OPTIONS, ORBIS_PAD_BUTTON_L3, ORBIS_PAD_BUTTON_R3,
    ORBIS_PAD_BUTTON_L1, ORBIS_PAD_BUTTON_R1,
    ORBIS_PAD_BUTTON_UP, ORBIS_PAD_BUTTON_DOWN, ORBIS_PAD_BUTTON_LEFT, ORBIS_PAD_BUTTON_RIGHT
};

/* SDL zaehlt nur die belegten Plaetze. */
static struct Pad *nth(int index)
{
    for (int i = 0; i < MAX_PADS; ++i) {
        if (pads[i].handle >= 0 && index-- == 0) {
            return &pads[i];
        }
    }
    return NULL;
}

static void PS4_JoystickDetect(void)
{
    int users[MAX_PADS] = { NO_USER, NO_USER, NO_USER, NO_USER }, first = NO_USER;
    const Uint64 now = SDL_GetTicks();
    if (now < next_look) {
        return;
    }
    next_look = now + 1000;
    if (sceUserServiceGetLoginUserIdList(users) != 0 && sceUserServiceGetInitialUser(&first) == 0) {
        users[0] = first;
    }
    for (int i = 0; i < MAX_PADS; ++i) { /* abgemeldet */
        bool there = false;
        for (int u = 0; u < MAX_PADS; ++u) {
            there |= users[u] == pads[i].user;
        }
        if (pads[i].handle >= 0 && !there) {
            const SDL_JoystickID id = pads[i].id;
            scePadClose(pads[i].handle);
            pads[i].handle = -1;
            pads[i].user = NO_USER;
            SDL_PrivateJoystickRemoved(id);
        }
    }
    /* Wer das Spiel gestartet hat, ist Spieler 1. */
    if (sceUserServiceGetInitialUser(&first) == 0) {
        for (int u = 1; u < MAX_PADS; ++u) {
            if (users[u] == first) {
                users[u] = users[0];
                users[0] = first;
            }
        }
    }
    for (int u = 0; u < MAX_PADS; ++u) {
        int place = -1;
        bool known = users[u] == NO_USER;
        for (int i = MAX_PADS - 1; i >= 0; --i) {
            known |= pads[i].handle >= 0 && pads[i].user == users[u];
            if (pads[i].handle < 0) {
                place = i;
            }
        }
        if (!known && place >= 0) {
            const int handle = scePadOpen(users[u], ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
            if (handle >= 0) {
                pads[place].user = users[u];
                pads[place].handle = handle;
                pads[place].player = -1;
                pads[place].id = SDL_GetNextObjectID();
                SDL_PrivateJoystickAdded(pads[place].id);
            }
        }
    }
}
static bool PS4_JoystickInit(void)
{
    for (int i = 0; i < MAX_PADS; ++i) {
        pads[i].handle = -1;
        pads[i].user = NO_USER;
    }
    next_look = 0;
    sceUserServiceInitialize(NULL); /* ein Fehler heisst nur: schon geschehen */
    scePadInit();
    PS4_JoystickDetect();
    return true;
}
static int PS4_JoystickGetCount(void)
{
    int n = 0;
    while (nth(n)) {
        ++n;
    }
    return n;
}
static bool PS4_JoystickIsDevicePresent(Uint16 vendor_id, Uint16 product_id, Uint16 version, const char *name) { return false; }
static const char *PS4_JoystickGetDeviceName(int device_index) { return "DUALSHOCK 4"; }
static const char *PS4_JoystickGetDevicePath(int device_index) { return NULL; }
static int PS4_JoystickGetDeviceSteamVirtualGamepadSlot(int device_index) { return -1; }
static int PS4_JoystickGetDevicePlayerIndex(int device_index)
{
    struct Pad *p = nth(device_index);
    return p ? p->player : -1;
}
static void PS4_JoystickSetDevicePlayerIndex(int device_index, int player_index)
{
    struct Pad *p = nth(device_index);
    if (p) {
        p->player = player_index;
    }
}
static SDL_GUID PS4_JoystickGetDeviceGUID(int device_index)
{
    return SDL_CreateJoystickGUID(SDL_HARDWARE_BUS_BLUETOOTH, USB_VENDOR_SONY, USB_PRODUCT_SONY_DS4_SLIM, 0, NULL, "DUALSHOCK 4", 0, 0);
}
static SDL_JoystickID PS4_JoystickGetDeviceInstanceID(int device_index)
{
    struct Pad *p = nth(device_index);
    return p ? p->id : 0;
}
static bool PS4_JoystickOpen(SDL_Joystick *joystick, int device_index)
{
    struct Pad *p = nth(device_index);
    if (!p) {
        return SDL_SetError("no such controller");
    }
    joystick->hwdata = (struct joystick_hwdata *)p;
    joystick->nbuttons = (int)SDL_arraysize(buttons);
    joystick->naxes = 6;
    SDL_SetBooleanProperty(SDL_GetJoystickProperties(joystick), SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, true);
    return true;
}
static bool PS4_JoystickRumble(SDL_Joystick *joystick, Uint16 low_frequency_rumble, Uint16 high_frequency_rumble)
{
    struct Pad *p = (struct Pad *)joystick->hwdata;
    OrbisPadVibeParam v;
    v.lgMotor = (Uint8)(low_frequency_rumble >> 8);
    v.smMotor = (Uint8)(high_frequency_rumble >> 8);
    return p && p->handle >= 0 && scePadSetVibration(p->handle, &v) == 0;
}
static bool PS4_JoystickRumbleTriggers(SDL_Joystick *joystick, Uint16 left_rumble, Uint16 right_rumble) { return SDL_Unsupported(); }
static bool PS4_JoystickSetLED(SDL_Joystick *joystick, Uint8 red, Uint8 green, Uint8 blue) { return SDL_Unsupported(); }
static bool PS4_JoystickSendEffect(SDL_Joystick *joystick, const void *data, int size) { return SDL_Unsupported(); }
static bool PS4_JoystickSetSensorsEnabled(SDL_Joystick *joystick, bool enabled) { return SDL_Unsupported(); }

static Sint16 stick_value(Uint8 v)
{
    return (Sint16)(v * 257 - 32768);
}
static void PS4_JoystickUpdate(SDL_Joystick *joystick)
{
    struct Pad *p = (struct Pad *)joystick->hwdata;
    const Uint64 now = SDL_GetTicksNS();
    OrbisPadData d;
    bool idle;
    if (!p || p->handle < 0 || p->id != joystick->instance_id) {
        return;
    }
    SDL_zero(d);
    idle = scePadReadState(p->handle, &d) != 0 || !d.connected || (d.buttons & (Uint32)INTERCEPTED);
    if (idle) { /* alles losgelassen, statt den letzten Stand zu halten */
        SDL_zero(d);
        d.leftStick.x = d.leftStick.y = d.rightStick.x = d.rightStick.y = 128;
    }
    for (int i = 0; i < (int)SDL_arraysize(buttons); ++i) {
        SDL_SendJoystickButton(now, joystick, (Uint8)i, (d.buttons & buttons[i]) != 0);
    }
    SDL_SendJoystickAxis(now, joystick, 0, stick_value(d.leftStick.x));
    SDL_SendJoystickAxis(now, joystick, 1, stick_value(d.leftStick.y));
    SDL_SendJoystickAxis(now, joystick, 2, stick_value(d.rightStick.x));
    SDL_SendJoystickAxis(now, joystick, 3, stick_value(d.rightStick.y));
    SDL_SendJoystickAxis(now, joystick, 4, stick_value(d.analogButtons.l2));
    SDL_SendJoystickAxis(now, joystick, 5, stick_value(d.analogButtons.r2));
}
static void PS4_JoystickClose(SDL_Joystick *joystick)
{
    joystick->hwdata = NULL;
}
static void PS4_JoystickQuit(void)
{
    for (int i = 0; i < MAX_PADS; ++i) {
        if (pads[i].handle >= 0) {
            scePadClose(pads[i].handle);
            pads[i].handle = -1;
        }
    }
}
static bool PS4_JoystickGetGamepadMapping(int device_index, SDL_GamepadMapping *out)
{
    SDL_InputMapping *const keys[] = { &out->a, &out->b, &out->x, &out->y, &out->back, &out->start, &out->leftstick, &out->rightstick,
                                       &out->leftshoulder, &out->rightshoulder, &out->dpup, &out->dpdown, &out->dpleft, &out->dpright };
    SDL_InputMapping *const axes[] = { &out->leftx, &out->lefty, &out->rightx, &out->righty, &out->lefttrigger, &out->righttrigger };
    SDL_COMPILE_TIME_ASSERT(buttons, SDL_arraysize(keys) == SDL_arraysize(buttons));
    SDL_zerop(out);
    for (Uint8 i = 0; i < SDL_arraysize(keys); ++i) {
        keys[i]->kind = EMappingKind_Button;
        keys[i]->target = i;
    }
    for (Uint8 i = 0; i < SDL_arraysize(axes); ++i) {
        axes[i]->kind = EMappingKind_Axis;
        axes[i]->target = i;
    }
    return true;
}

SDL_JoystickDriver SDL_DUMMY_JoystickDriver = {
    PS4_JoystickInit,
    PS4_JoystickGetCount,
    PS4_JoystickDetect,
    PS4_JoystickIsDevicePresent,
    PS4_JoystickGetDeviceName,
    PS4_JoystickGetDevicePath,
    PS4_JoystickGetDeviceSteamVirtualGamepadSlot,
    PS4_JoystickGetDevicePlayerIndex,
    PS4_JoystickSetDevicePlayerIndex,
    PS4_JoystickGetDeviceGUID,
    PS4_JoystickGetDeviceInstanceID,
    PS4_JoystickOpen,
    PS4_JoystickRumble,
    PS4_JoystickRumbleTriggers,
    PS4_JoystickSetLED,
    PS4_JoystickSendEffect,
    PS4_JoystickSetSensorsEnabled,
    PS4_JoystickUpdate,
    PS4_JoystickClose,
    PS4_JoystickQuit,
    PS4_JoystickGetGamepadMapping
};
