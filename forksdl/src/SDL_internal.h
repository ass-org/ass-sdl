/*
 * forksdl: replacement for SDL's private "SDL_internal.h".
 *
 * The SDL_GPU sources of the fork are built OUTSIDE of the SDL library, against the
 * public headers of the system SDL3 (>= 3.2.0). This header provides the small subset of
 * the private SDL environment that they need, using public API only.
 */
#ifndef FSDL_internal_h_
#define FSDL_internal_h_

/* Same as SDL_internal.h: needed for some libc extensions used by the backends. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include <SDL3/SDL.h>
#include <forksdl/FSDL_gpu.h>  /* upstream gets SDL_gpu.h through SDL.h */
#include "SDL_hashtable.h"
#include "FSDL_ext.h"

#ifndef CHECK_PARAM
#define CHECK_PARAM(invalid) if (invalid)
#endif

#ifndef SDL_DebugLogBackend
#define SDL_DebugLogBackend(subsystem, backend) ((void)(subsystem), (void)(backend))
#endif

/* Backend selection, normally provided by SDL_build_config.h. */
#if defined(SDL_PLATFORM_WINDOWS)
#  define FSDL_GPU_D3D12  1
#elif defined(SDL_PLATFORM_APPLE)
#  define FSDL_GPU_METAL  1
#else
#  define FSDL_GPU_VULKAN 1
#endif

#endif /* FSDL_internal_h_ */
