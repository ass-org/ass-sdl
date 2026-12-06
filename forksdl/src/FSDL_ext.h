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

/*
 * Keeping all non-upstream code in FSDL_ext.{h,c} allows re-importing upstream src/gpu/
 * via ../ass-devtools/scripts/forksdl_import.py without manual patches.
 */
#ifndef FSDL_ext_h_
#define FSDL_ext_h_

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

typedef struct SDL_VideoDevice SDL_VideoDevice;

/* Minimal replacement for SDL's private SDL_VideoDevice struct, holding only the hooks
 * referenced by src/gpu/ (currently Vulkan_CreateSurface). */
struct SDL_VideoDevice
{
    bool (*Vulkan_CreateSurface)(
        SDL_VideoDevice *_this,
        SDL_Window *window,
        VkInstance instance,
        const struct VkAllocationCallbacks *allocator,
        VkSurfaceKHR *surface);
};

/* Replaces the private SDL_GetVideoDevice(): returns NULL if the video subsystem is not
 * initialized, or a pointer to a static SDL_VideoDevice wired to FSDL_Vulkan_CreateSurface. */
SDL_VideoDevice *FSDL_GetVideoDevice(void);

/* Creates a VkSurfaceKHR for any SDL_Window (even without SDL_WINDOW_VULKAN) using the
 * native window handles exposed by SDL_GetWindowProperties(). */
bool FSDL_Vulkan_CreateSurface(
    SDL_VideoDevice *_this,
    SDL_Window *window,
    VkInstance instance,
    const struct VkAllocationCallbacks *allocator,
    VkSurfaceKHR *surface);

/* Replaces SDL 3.4's private SDL_windowevents_c.h hooks using public SDL_AddEventWatch(). */
#ifndef SDL_WINDOW_EVENT_WATCH_NORMAL
#define SDL_WINDOW_EVENT_WATCH_NORMAL 0
#define SDL_AddWindowEventWatch(priority, filter, userdata) ((void)(priority), (void)SDL_AddEventWatch((filter), (userdata)))
#define SDL_RemoveWindowEventWatch(priority, filter, userdata) ((void)(priority), SDL_RemoveEventWatch((filter), (userdata)))
#endif

#ifdef SDL_PLATFORM_WINDOWS
#define D3D_GUID(X) (&(X))
#define D3D_SAFE_RELEASE(X)      \
    if (X) {                     \
        (X)->lpVtbl->Release(X); \
        X = NULL;                \
    }
#define D3D_CALL_RET(THIS, FUNC, ...) ((THIS)->lpVtbl->FUNC((THIS), __VA_ARGS__))
#define WIN_UTF8ToStringW(S) ((wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", (S), SDL_strlen(S) + 1))
bool FSDL_IsWindows11OrGreater(void);
#define WIN_IsWindows11OrGreater() FSDL_IsWindows11OrGreater()
#endif

#endif /* FSDL_ext_h_ */
