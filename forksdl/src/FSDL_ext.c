/*
 * forksdl: functions and shims specific to forksdl that do not exist in upstream SDL_GPU.
 * This file is part of ASS.
 *
 * ASS is free software: you can redistribute it and/or modify it under the terms of the Affero GNU
 * General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 *
 * ASS is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even
 * the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the Affero GNU
 * General Public License for more details.
 *
 * You should have received a copy of the Affero GNU General Public License along with ASS.
 * If not, see <https://www.gnu.org/licenses/>
 *
 * Copyright 2026 ludolpif <ludolpif@ass-project.org> and ASS contributors.
 */
#include "FSDL_ext.h"

#if !defined(__APPLE__) && !defined(_WIN32)
#include <vulkan/vulkan.h>

/* Local WSI structs (avoid requiring X11/XCB/Wayland/Win32 dev headers).
 * Their VK_STRUCTURE_TYPE_*_SURFACE_CREATE_INFO_KHR values come from <vulkan/vulkan_core.h>. */

typedef struct FSDL_VkWaylandSurfaceCreateInfoKHR
{
    VkStructureType sType;
    const void *pNext;
    VkFlags flags;
    void *display;
    void *surface;
} FSDL_VkWaylandSurfaceCreateInfoKHR;

typedef VkResult(VKAPI_PTR *FSDL_PFN_vkCreateWaylandSurfaceKHR)(
    VkInstance instance,
    const FSDL_VkWaylandSurfaceCreateInfoKHR *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkSurfaceKHR *pSurface);

typedef struct FSDL_VkXcbSurfaceCreateInfoKHR
{
    VkStructureType sType;
    const void *pNext;
    VkFlags flags;
    void *connection;
    Uint32 window;
} FSDL_VkXcbSurfaceCreateInfoKHR;

typedef VkResult(VKAPI_PTR *FSDL_PFN_vkCreateXcbSurfaceKHR)(
    VkInstance instance,
    const FSDL_VkXcbSurfaceCreateInfoKHR *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkSurfaceKHR *pSurface);

typedef struct FSDL_VkXlibSurfaceCreateInfoKHR
{
    VkStructureType sType;
    const void *pNext;
    VkFlags flags;
    void *dpy;
    unsigned long window;
} FSDL_VkXlibSurfaceCreateInfoKHR;

typedef VkResult(VKAPI_PTR *FSDL_PFN_vkCreateXlibSurfaceKHR)(
    VkInstance instance,
    const FSDL_VkXlibSurfaceCreateInfoKHR *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkSurfaceKHR *pSurface);

typedef struct FSDL_VkWin32SurfaceCreateInfoKHR
{
    VkStructureType sType;
    const void *pNext;
    VkFlags flags;
    void *hinstance;
    void *hwnd;
} FSDL_VkWin32SurfaceCreateInfoKHR;

typedef VkResult(VKAPI_PTR *FSDL_PFN_vkCreateWin32SurfaceKHR)(
    VkInstance instance,
    const FSDL_VkWin32SurfaceCreateInfoKHR *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkSurfaceKHR *pSurface);

typedef void *(SDLCALL *FSDL_PFN_XGetXCBConnection)(void *dpy);

static SDL_VideoDevice g_fsdl_video_device = {
    FSDL_Vulkan_CreateSurface,
};

SDL_VideoDevice *FSDL_GetVideoDevice(void)
{
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
        return NULL;
    }
    return &g_fsdl_video_device;
}

static bool FSDL_CreateX11Surface(
    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr,
    SDL_PropertiesID props,
    VkInstance instance,
    const struct VkAllocationCallbacks *allocator,
    VkSurfaceKHR *surface)
{
    void *xdisplay = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
    Sint64 xwindow = SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
    if (!xdisplay || xwindow == 0) {
        return false;
    }

    FSDL_PFN_vkCreateXcbSurfaceKHR vkCreateXcbSurfaceKHR =
        (FSDL_PFN_vkCreateXcbSurfaceKHR)vkGetInstanceProcAddr(instance, "vkCreateXcbSurfaceKHR");
    if (vkCreateXcbSurfaceKHR) {
        const char *lib_name = SDL_GetHint("SDL_X11_XCB_LIBRARY");
        SDL_SharedObject *x11_xcb = NULL;
        if (lib_name && *lib_name) {
            /* ASS_SBOM_DYNLIB(ignore) */
            x11_xcb = SDL_LoadObject(lib_name);
        } else {
            /* ASS_SBOM_DYNLIB(os=linux, lib="libX11-xcb.so", ver="1|unversioned", reason="X11/XCB Vulkan surface") */
            x11_xcb = SDL_LoadObject("libX11-xcb.so.1");
            if (!x11_xcb) {
                /* ASS_SBOM_DYNLIB(ignore) */
                x11_xcb = SDL_LoadObject("libX11-xcb.so");
            }
        }
        if (x11_xcb) {
            FSDL_PFN_XGetXCBConnection get_xcb_conn =
                (FSDL_PFN_XGetXCBConnection)SDL_LoadFunction(x11_xcb, "XGetXCBConnection");
            if (get_xcb_conn) {
                void *connection = get_xcb_conn(xdisplay);
                if (connection) {
                    FSDL_VkXcbSurfaceCreateInfoKHR createInfo;
                    SDL_zero(createInfo);
                    createInfo.sType = VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR;
                    createInfo.connection = connection;
                    createInfo.window = (Uint32)xwindow;
                    VkResult res = vkCreateXcbSurfaceKHR(instance, &createInfo, allocator, surface);
                    SDL_UnloadObject(x11_xcb);
                    if (res != VK_SUCCESS) {
                        return SDL_SetError("vkCreateXcbSurfaceKHR failed: %d", (int)res);
                    }
                    return true;
                }
            }
            SDL_UnloadObject(x11_xcb);
        }
    }

    FSDL_PFN_vkCreateXlibSurfaceKHR vkCreateXlibSurfaceKHR =
        (FSDL_PFN_vkCreateXlibSurfaceKHR)vkGetInstanceProcAddr(instance, "vkCreateXlibSurfaceKHR");
    if (!vkCreateXlibSurfaceKHR) {
        return SDL_SetError("Neither VK_KHR_xcb_surface nor VK_KHR_xlib_surface is available");
    }

    FSDL_VkXlibSurfaceCreateInfoKHR createInfo;
    SDL_zero(createInfo);
    createInfo.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
    createInfo.dpy = xdisplay;
    createInfo.window = (unsigned long)xwindow;
    VkResult res = vkCreateXlibSurfaceKHR(instance, &createInfo, allocator, surface);
    if (res != VK_SUCCESS) {
        return SDL_SetError("vkCreateXlibSurfaceKHR failed: %d", (int)res);
    }
    return true;
}

bool FSDL_Vulkan_CreateSurface(
    SDL_VideoDevice *_this,
    SDL_Window *window,
    VkInstance instance,
    const struct VkAllocationCallbacks *allocator,
    VkSurfaceKHR *surface)
{
    (void)_this;

    if (!window) {
        return SDL_InvalidParamError("window");
    }
    if (!instance) {
        return SDL_InvalidParamError("instance");
    }
    if (!surface) {
        return SDL_InvalidParamError("surface");
    }

    if (SDL_GetWindowFlags(window) & SDL_WINDOW_VULKAN) {
        return SDL_Vulkan_CreateSurface(window, instance, allocator, surface);
    }

    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr =
        (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
    if (!vkGetInstanceProcAddr) {
        return SDL_SetError("Vulkan is not loaded");
    }

    SDL_PropertiesID props = SDL_GetWindowProperties(window);
    if (!props) {
        return false;
    }

    /* Wayland */
    void *wl_display = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, NULL);
    void *wl_surface = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, NULL);
    if (wl_display && wl_surface) {
        FSDL_PFN_vkCreateWaylandSurfaceKHR vkCreateWaylandSurfaceKHR =
            (FSDL_PFN_vkCreateWaylandSurfaceKHR)vkGetInstanceProcAddr(instance, "vkCreateWaylandSurfaceKHR");
        if (!vkCreateWaylandSurfaceKHR) {
            return SDL_SetError("VK_KHR_wayland_surface extension is not enabled in the Vulkan instance");
        }
        FSDL_VkWaylandSurfaceCreateInfoKHR createInfo;
        SDL_zero(createInfo);
        createInfo.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
        createInfo.display = wl_display;
        createInfo.surface = wl_surface;
        VkResult res = vkCreateWaylandSurfaceKHR(instance, &createInfo, allocator, surface);
        if (res != VK_SUCCESS) {
            return SDL_SetError("vkCreateWaylandSurfaceKHR failed: %d", (int)res);
        }
        return true;
    }

    /* X11 (XCB preferred, fallback to Xlib) */
    if (SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL)) {
        return FSDL_CreateX11Surface(vkGetInstanceProcAddr, props, instance, allocator, surface);
    }

    /* Win32 */
    void *hwnd = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    void *hinstance = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, NULL);
    if (hwnd && hinstance) {
        FSDL_PFN_vkCreateWin32SurfaceKHR vkCreateWin32SurfaceKHR =
            (FSDL_PFN_vkCreateWin32SurfaceKHR)vkGetInstanceProcAddr(instance, "vkCreateWin32SurfaceKHR");
        if (!vkCreateWin32SurfaceKHR) {
            return SDL_SetError("VK_KHR_win32_surface extension is not enabled in the Vulkan instance");
        }
        FSDL_VkWin32SurfaceCreateInfoKHR createInfo;
        SDL_zero(createInfo);
        createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        createInfo.hinstance = hinstance;
        createInfo.hwnd = hwnd;
        VkResult res = vkCreateWin32SurfaceKHR(instance, &createInfo, allocator, surface);
        if (res != VK_SUCCESS) {
            return SDL_SetError("vkCreateWin32SurfaceKHR failed: %d", (int)res);
        }
        return true;
    }

    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver && SDL_strcmp(driver, "offscreen") == 0) {
        PFN_vkCreateHeadlessSurfaceEXT vkCreateHeadlessSurfaceEXT =
            (PFN_vkCreateHeadlessSurfaceEXT)vkGetInstanceProcAddr(instance, "vkCreateHeadlessSurfaceEXT");
        if (!vkCreateHeadlessSurfaceEXT) {
            return SDL_SetError("VK_EXT_headless_surface extension is not available");
        }
        VkHeadlessSurfaceCreateInfoEXT createInfo;
        SDL_zero(createInfo);
        createInfo.sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT;
        VkResult res = vkCreateHeadlessSurfaceEXT(instance, &createInfo, allocator, surface);
        if (res != VK_SUCCESS) {
            return SDL_SetError("vkCreateHeadlessSurfaceEXT failed: %d", (int)res);
        }
        return true;
    }

    return SDL_SetError("FSDL_Vulkan_CreateSurface: unsupported video driver '%s' for non-Vulkan window",
                        driver ? driver : "(none)");
}

#endif /* !__APPLE__ && !_WIN32 */

#if defined(__APPLE__) || defined(_WIN32)
SDL_VideoDevice *FSDL_GetVideoDevice(void)
{
    static int g_fsdl_dummy_video_device = 0;
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
        return NULL;
    }
    return (SDL_VideoDevice *)&g_fsdl_dummy_video_device;
}
#endif

#ifdef _WIN32
typedef struct FSDL_RTL_OSVERSIONINFOW
{
    Uint32 dwOSVersionInfoSize;
    Uint32 dwMajorVersion;
    Uint32 dwMinorVersion;
    Uint32 dwBuildNumber;
    Uint32 dwPlatformId;
    Uint16 szCSDVersion[128];
} FSDL_RTL_OSVERSIONINFOW;

typedef Sint32 (__stdcall *FSDL_PFN_RtlGetVersion)(FSDL_RTL_OSVERSIONINFOW *lpVersionInformation);

bool FSDL_IsWindows11OrGreater(void)
{
    static int cached = -1;
    if (cached < 0) {
        int res = 0;
        SDL_SharedObject *ntdll = SDL_LoadObject("ntdll.dll");
        if (ntdll) {
            FSDL_PFN_RtlGetVersion pfnRtlGetVersion =
                (FSDL_PFN_RtlGetVersion)SDL_LoadFunction(ntdll, "RtlGetVersion");
            if (pfnRtlGetVersion) {
                FSDL_RTL_OSVERSIONINFOW osvi;
                SDL_zero(osvi);
                osvi.dwOSVersionInfoSize = sizeof(osvi);
                if (pfnRtlGetVersion(&osvi) == 0) {
                    res = (osvi.dwMajorVersion > 10 ||
                           (osvi.dwMajorVersion == 10 && osvi.dwBuildNumber >= 22000))
                              ? 1
                              : 0;
                }
            }
            SDL_UnloadObject(ntdll);
        }
        cached = res;
    }
    return cached != 0;
}
#endif
