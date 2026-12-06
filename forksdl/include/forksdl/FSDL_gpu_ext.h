/*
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

#ifndef FSDL_gpu_ext_h_
#define FSDL_gpu_ext_h_
/* ============================================================================
 * forksdl External Memory (DMA-BUF) & Timeline Semaphore Extensions
 * ============================================================================ */

/* forksdl: SDL_HINT_GPU_DRIVER lives in SDL_hints.h upstream. Distinct value so it
 * does not interfere with the system SDL. */
#define FSDL_HINT_GPU_DRIVER "FSDL_GPU_DRIVER"

/* for FSDL_CreateGPUDeviceWithProperties() */
#define FSDL_PROP_GPU_DEVICE_CREATE_EXTERNAL_SHARING_BOOLEAN   "FSDL.gpu.device.create.external_sharing"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef struct FSDL_GPUTimelineSemaphore FSDL_GPUTimelineSemaphore;

typedef struct FSDL_GPUDmaBufImportInfo {
    FSDL_GPUTextureFormat     format;
    FSDL_GPUTextureUsageFlags usage;
    Uint32                    width;
    Uint32                    height;
    int                       dmabuf_fd; /* Callee duplicates internally; caller keeps ownership */
    Uint32                    stride;
    Uint64                    offset;
    Uint64                    modifier;  /* Explicit DRM format modifier, or UINT64_MAX for invalid/linear */
} FSDL_GPUDmaBufImportInfo;

typedef struct FSDL_GPUExternalHandleImportInfo {
    FSDL_GPUTextureFormat     format;
    FSDL_GPUTextureUsageFlags usage;
    Uint32                    width;
    Uint32                    height;
    Uint64                    handle;          /* Win32 NT HANDLE, macOS IOSurfaceRef ptr, or IOSurfaceID */
    bool                      is_iosurface_id; /* macOS only: true = IOSurfaceID, false = IOSurfaceRef ptr */
    Uint32                    plane;           /* Multi-planar plane index (e.g. 0=Y, 1=UV for NV12/P010) */
} FSDL_GPUExternalHandleImportInfo;

extern SDL_DECLSPEC FSDL_GPUTexture *SDLCALL FSDL_CreateGPUExportableTexture(
    FSDL_GPUDevice *device,
    const FSDL_GPUTextureCreateInfo *createinfo);

extern SDL_DECLSPEC FSDL_GPUTexture *SDLCALL FSDL_ImportGPUTextureDmaBuf(
    FSDL_GPUDevice *device,
    const FSDL_GPUDmaBufImportInfo *info);

extern SDL_DECLSPEC FSDL_GPUTexture *SDLCALL FSDL_ImportGPUTextureHandle(
    FSDL_GPUDevice *device,
    const FSDL_GPUExternalHandleImportInfo *info);

extern SDL_DECLSPEC bool SDLCALL FSDL_ExportGPUTextureDmaBuf(
    FSDL_GPUDevice *device,
    FSDL_GPUTexture *texture,
    int *out_fd,
    Uint32 *out_stride,
    Uint64 *out_size,
    Uint64 *out_modifier);

extern SDL_DECLSPEC bool SDLCALL FSDL_ExportGPUTextureHandle(
    FSDL_GPUDevice *device,
    FSDL_GPUTexture *texture,
    Uint64 *out_handle,
    Uint32 *out_stride,
    Uint64 *out_size,
    Uint64 *out_modifier);

extern SDL_DECLSPEC FSDL_GPUTimelineSemaphore *SDLCALL FSDL_CreateGPUTimelineSemaphore(
    FSDL_GPUDevice *device,
    Uint64 initial_value);

extern SDL_DECLSPEC void SDLCALL FSDL_DestroyGPUTimelineSemaphore(
    FSDL_GPUDevice *device,
    FSDL_GPUTimelineSemaphore *sem);

extern SDL_DECLSPEC bool SDLCALL FSDL_ExportGPUTimelineSemaphoreFD(
    FSDL_GPUDevice *device,
    FSDL_GPUTimelineSemaphore *sem,
    int *out_fd);

extern SDL_DECLSPEC bool SDLCALL FSDL_ExportGPUTimelineSemaphoreHandle(
    FSDL_GPUDevice *device,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 *out_handle);

extern SDL_DECLSPEC FSDL_GPUTimelineSemaphore *SDLCALL FSDL_ImportGPUTimelineSemaphoreFD(
    FSDL_GPUDevice *device,
    int fd);

extern SDL_DECLSPEC FSDL_GPUTimelineSemaphore *SDLCALL FSDL_ImportGPUTimelineSemaphoreHandle(
    FSDL_GPUDevice *device,
    Uint64 handle);

extern SDL_DECLSPEC bool SDLCALL FSDL_AddGPUCommandBufferWaitSemaphore(
    FSDL_GPUCommandBuffer *command_buffer,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 value);

extern SDL_DECLSPEC bool SDLCALL FSDL_AddGPUCommandBufferSignalSemaphore(
    FSDL_GPUCommandBuffer *command_buffer,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 value);

extern SDL_DECLSPEC bool SDLCALL FSDL_GetGPUTimelineSemaphoreValue(
    FSDL_GPUDevice *device,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 *out_value);


#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* FSDL_gpu_ext_h_ */
