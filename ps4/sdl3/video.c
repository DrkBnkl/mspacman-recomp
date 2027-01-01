/* SDL 3 auf der PS4: ein Fenster von 1920x1080 und Vulkan ueber ps4-kit (RADV, Anzeige ueber VideoOut).
   Ersetzt src/video/dummy/SDL_nullvideo.c. */
#include "SDL_internal.h"
#include "../SDL_sysvideo.h"
#include "../SDL_vulkan_internal.h"
#include "../../events/SDL_events_c.h"
#include "../../events/SDL_keyboard_c.h"
#include "../../events/SDL_windowevents_c.h"

extern void *ps4kit_vk_get_instance_proc_addr(void);

static bool PS4_VideoInit(SDL_VideoDevice *_this)
{
    SDL_DisplayMode mode;
    SDL_zero(mode);
    mode.format = SDL_PIXELFORMAT_XRGB8888;
    mode.w = 1920;
    mode.h = 1080;
    mode.refresh_rate_numerator = 60000; /* 59,94 Hz */
    mode.refresh_rate_denominator = 1001;
    return SDL_AddBasicVideoDisplay(&mode) != 0;
}
static void PS4_VideoQuit(SDL_VideoDevice *_this) {}
static void PS4_PumpEvents(SDL_VideoDevice *_this) {}

static bool PS4_CreateWindow(SDL_VideoDevice *_this, SDL_Window *window, SDL_PropertiesID props)
{
    window->x = window->y = 0;
    window->w = 1920;
    window->h = 1080;
    SDL_SetMouseFocus(window);
    SDL_SetKeyboardFocus(window);
    return true;
}
static void PS4_SetWindowSize(SDL_VideoDevice *_this, SDL_Window *window)
{
    SDL_SendWindowEvent(window, SDL_EVENT_WINDOW_RESIZED, 1920, 1080);
}
static SDL_FullscreenResult PS4_SetWindowFullscreen(SDL_VideoDevice *_this, SDL_Window *window, SDL_VideoDisplay *display, SDL_FullscreenOp fullscreen)
{
    return SDL_FULLSCREEN_SUCCEEDED;
}

static bool PS4_Vulkan_LoadLibrary(SDL_VideoDevice *_this, const char *path)
{
    PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)ps4kit_vk_get_instance_proc_addr();
    if (!get) {
        return SDL_SetError("RADV is not there");
    }
    _this->vulkan_config.loader_handle = (SDL_SharedObject *)get; /* nur als Zeichen: geladen */
    _this->vulkan_config.vkGetInstanceProcAddr = (SDL_FunctionPointer)get;
    _this->vulkan_config.vkEnumerateInstanceExtensionProperties = (SDL_FunctionPointer)get(VK_NULL_HANDLE, "vkEnumerateInstanceExtensionProperties");
    return true;
}
static void PS4_Vulkan_UnloadLibrary(SDL_VideoDevice *_this)
{
    _this->vulkan_config.loader_handle = NULL;
}
static char const *const *PS4_Vulkan_GetInstanceExtensions(SDL_VideoDevice *_this, Uint32 *count)
{
    static const char *const names[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME };
    if (count) {
        *count = SDL_arraysize(names);
    }
    return names;
}
static bool PS4_Vulkan_CreateSurface(SDL_VideoDevice *_this, SDL_Window *window, VkInstance instance, const struct VkAllocationCallbacks *allocator, VkSurfaceKHR *surface)
{
    PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)_this->vulkan_config.vkGetInstanceProcAddr;
    PFN_vkCreateHeadlessSurfaceEXT create = (PFN_vkCreateHeadlessSurfaceEXT)get(instance, "vkCreateHeadlessSurfaceEXT");
    VkHeadlessSurfaceCreateInfoEXT info;
    VkResult result;
    if (!create) {
        return SDL_SetError(VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME " is not enabled");
    }
    SDL_zero(info);
    info.sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT;
    result = create(instance, &info, allocator, surface);
    return result == VK_SUCCESS ? true : SDL_SetError("vkCreateHeadlessSurfaceEXT: %s", SDL_Vulkan_GetResultString(result));
}
static void PS4_Vulkan_DestroySurface(SDL_VideoDevice *_this, VkInstance instance, VkSurfaceKHR surface, const struct VkAllocationCallbacks *allocator)
{
    SDL_Vulkan_DestroySurface_Internal(_this->vulkan_config.vkGetInstanceProcAddr, instance, surface, allocator);
}

static void PS4_DeleteDevice(SDL_VideoDevice *device)
{
    SDL_free(device);
}
static SDL_VideoDevice *PS4_CreateDevice(void)
{
    SDL_VideoDevice *device = (SDL_VideoDevice *)SDL_calloc(1, sizeof(*device));
    if (!device) {
        return NULL;
    }
    device->VideoInit = PS4_VideoInit;
    device->VideoQuit = PS4_VideoQuit;
    device->PumpEvents = PS4_PumpEvents;
    device->CreateSDLWindow = PS4_CreateWindow;
    device->SetWindowSize = PS4_SetWindowSize;
    device->SetWindowFullscreen = PS4_SetWindowFullscreen;
    device->Vulkan_LoadLibrary = PS4_Vulkan_LoadLibrary;
    device->Vulkan_UnloadLibrary = PS4_Vulkan_UnloadLibrary;
    device->Vulkan_GetInstanceExtensions = PS4_Vulkan_GetInstanceExtensions;
    device->Vulkan_CreateSurface = PS4_Vulkan_CreateSurface;
    device->Vulkan_DestroySurface = PS4_Vulkan_DestroySurface;
    device->device_caps = VIDEO_DEVICE_CAPS_FULLSCREEN_ONLY;
    device->free = PS4_DeleteDevice;
    return device;
}
VideoBootStrap DUMMY_bootstrap = { "ps4", "PS4 (VideoOut, RADV)", PS4_CreateDevice, NULL, false };
