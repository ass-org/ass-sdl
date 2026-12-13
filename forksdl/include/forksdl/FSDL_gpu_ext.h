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
#define FSDL_PROP_GPU_DEVICE_CREATE_EXTERNAL_SHARING_BOOLEAN "FSDL.gpu.device.create.external_sharing"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef struct FSDL_GPUTimelineSemaphore FSDL_GPUTimelineSemaphore;

typedef struct FSDL_GPUDmaBufImportInfo {
    FSDL_GPUTextureFormat format;
    FSDL_GPUTextureUsageFlags usage;
    Uint32 width;
    Uint32 height;
    int dmabuf_fd; /* Callee duplicates internally; caller keeps ownership */
    Uint32 stride;
    Uint64 offset;
    Uint64 modifier; /* Explicit DRM format modifier, or UINT64_MAX for invalid/linear */
} FSDL_GPUDmaBufImportInfo;

typedef struct FSDL_GPUExternalHandleImportInfo {
    FSDL_GPUTextureFormat format;
    FSDL_GPUTextureUsageFlags usage;
    Uint32 width;
    Uint32 height;
    Uint64 handle;        /* Win32 NT HANDLE, macOS IOSurfaceRef ptr, or IOSurfaceID */
    bool is_iosurface_id; /* macOS only: true = IOSurfaceID, false = IOSurfaceRef ptr */
    Uint32 plane;         /* Multi-planar plane index (e.g. 0=Y, 1=UV for NV12/P010) */
} FSDL_GPUExternalHandleImportInfo;

/**
 * \brief Create a GPU texture backed by exportable external memory (DMA-BUF / Win32 NT handle / IOSurface).
 * \param device ForkSDL GPU device.
 * \param createinfo Texture creation parameters.
 * \return Newly created exportable FSDL_GPUTexture, or NULL on failure.
 * \pre \p device and \p createinfo must be non-NULL; \p device must have external sharing enabled.
 * \post Texture is allocated and eligible for FSDL_ExportGPUTextureDmaBuf() or FSDL_ExportGPUTextureHandle().
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \c FSDL_GPUTexture* and must release it via FSDL_ReleaseGPUTexture().
 */
extern SDL_DECLSPEC FSDL_GPUTexture *SDLCALL FSDL_CreateGPUExportableTexture(FSDL_GPUDevice *device, const FSDL_GPUTextureCreateInfo *createinfo);

/**
 * \brief Import an external Linux DMA-BUF file descriptor as a ForkSDL GPU texture.
 * \param device ForkSDL GPU device.
 * \param info DMA-BUF import descriptor (format, usage, dimensions, fd, stride, offset, modifier).
 * \return Newly imported FSDL_GPUTexture, or NULL on failure.
 * \pre \p device and \p info must be non-NULL; \p info->dmabuf_fd must be a valid DMA-BUF fd.
 * \post GPU texture wraps the imported DMA-BUF memory.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Callee duplicates \p info->dmabuf_fd internally (caller keeps ownership of original fd); caller owns the returned \c FSDL_GPUTexture*.
 */
extern SDL_DECLSPEC FSDL_GPUTexture *SDLCALL FSDL_ImportGPUTextureDmaBuf(FSDL_GPUDevice *device, const FSDL_GPUDmaBufImportInfo *info);

/**
 * \brief Import a platform-native external handle (Win32 NT HANDLE or macOS IOSurface) as a ForkSDL GPU texture.
 * \param device ForkSDL GPU device.
 * \param info External handle import descriptor.
 * \return Newly imported FSDL_GPUTexture, or NULL on failure.
 * \pre \p device and \p info must be non-NULL.
 * \post GPU texture wraps the imported external memory.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller retains ownership of \p info->handle and owns the returned \c FSDL_GPUTexture*.
 */
extern SDL_DECLSPEC FSDL_GPUTexture *SDLCALL FSDL_ImportGPUTextureHandle(FSDL_GPUDevice *device, const FSDL_GPUExternalHandleImportInfo *info);

/**
 * \brief Export a GPU texture's backing memory as a Linux DMA-BUF file descriptor.
 * \param device ForkSDL GPU device.
 * \param texture Exportable GPU texture created with FSDL_CreateGPUExportableTexture().
 * \param out_fd Output pointer receiving the duplicated DMA-BUF fd.
 * \param out_stride Optional output row stride in bytes (may be NULL).
 * \param out_size Optional output allocation size in bytes (may be NULL).
 * \param out_modifier Optional output DRM format modifier (may be NULL).
 * \return true on success, false on failure.
 * \pre \p device, \p texture, and \p out_fd must be non-NULL.
 * \post \p *out_fd receives a valid DMA-BUF fd on success.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \p *out_fd and must close() it when done.
 */
extern SDL_DECLSPEC bool SDLCALL FSDL_ExportGPUTextureDmaBuf(FSDL_GPUDevice *device, FSDL_GPUTexture *texture, int *out_fd, Uint32 *out_stride,
                                                             Uint64 *out_size, Uint64 *out_modifier);

/**
 * \brief Export a GPU texture's backing memory as a platform-native external handle.
 * \param device ForkSDL GPU device.
 * \param texture Exportable GPU texture created with FSDL_CreateGPUExportableTexture().
 * \param out_handle Output pointer receiving the Win32 NT HANDLE or macOS IOSurfaceRef/ID.
 * \param out_stride Optional output row stride in bytes (may be NULL).
 * \param out_size Optional output allocation size in bytes (may be NULL).
 * \param out_modifier Optional output format modifier (may be NULL).
 * \return true on success, false on failure.
 * \pre \p device, \p texture, and \p out_handle must be non-NULL.
 * \post \p *out_handle receives a valid platform handle on success.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \p *out_handle according to platform rules.
 */
extern SDL_DECLSPEC bool SDLCALL FSDL_ExportGPUTextureHandle(FSDL_GPUDevice *device, FSDL_GPUTexture *texture, Uint64 *out_handle, Uint32 *out_stride,
                                                             Uint64 *out_size, Uint64 *out_modifier);

/**
 * \brief Create an exportable GPU timeline semaphore for cross-process synchronization.
 * \param device ForkSDL GPU device.
 * \param initial_value Initial 64-bit timeline counter value.
 * \return Newly created FSDL_GPUTimelineSemaphore, or NULL on failure.
 * \pre \p device must be non-NULL.
 * \post Timeline semaphore is created with counter set to \p initial_value.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \c FSDL_GPUTimelineSemaphore* and must destroy it via FSDL_DestroyGPUTimelineSemaphore().
 */
extern SDL_DECLSPEC FSDL_GPUTimelineSemaphore *SDLCALL FSDL_CreateGPUTimelineSemaphore(FSDL_GPUDevice *device, Uint64 initial_value);

/**
 * \brief Destroy a GPU timeline semaphore.
 * \param device ForkSDL GPU device.
 * \param sem Timeline semaphore to destroy (may be NULL).
 * \pre \p device must be non-NULL; all GPU work referencing \p sem must be complete.
 * \post \p sem is destroyed.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Consumes and frees \p sem.
 */
extern SDL_DECLSPEC void SDLCALL FSDL_DestroyGPUTimelineSemaphore(FSDL_GPUDevice *device, FSDL_GPUTimelineSemaphore *sem);

/**
 * \brief Export a GPU timeline semaphore as a Linux opaque sync FD.
 * \param device ForkSDL GPU device.
 * \param sem Timeline semaphore to export.
 * \param out_fd Output pointer receiving the semaphore FD.
 * \return true on success, false on failure.
 * \pre \p device, \p sem, and \p out_fd must be non-NULL.
 * \post \p *out_fd receives a valid semaphore FD on success.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \p *out_fd and must close() it when done.
 */
extern SDL_DECLSPEC bool SDLCALL FSDL_ExportGPUTimelineSemaphoreFD(FSDL_GPUDevice *device, FSDL_GPUTimelineSemaphore *sem, int *out_fd);

/**
 * \brief Export a GPU timeline semaphore as a platform-native external handle.
 * \param device ForkSDL GPU device.
 * \param sem Timeline semaphore to export.
 * \param out_handle Output pointer receiving the platform handle.
 * \return true on success, false on failure.
 * \pre \p device, \p sem, and \p out_handle must be non-NULL.
 * \post \p *out_handle receives a valid platform handle on success.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \p *out_handle according to platform rules.
 */
extern SDL_DECLSPEC bool SDLCALL FSDL_ExportGPUTimelineSemaphoreHandle(FSDL_GPUDevice *device, FSDL_GPUTimelineSemaphore *sem, Uint64 *out_handle);

/**
 * \brief Import a Linux opaque sync FD as a GPU timeline semaphore.
 * \param device ForkSDL GPU device.
 * \param fd Valid semaphore file descriptor.
 * \return Newly imported FSDL_GPUTimelineSemaphore, or NULL on failure.
 * \pre \p device must be non-NULL and \p fd >= 0.
 * \post Timeline semaphore wraps the imported sync object.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \c FSDL_GPUTimelineSemaphore* and must destroy it via FSDL_DestroyGPUTimelineSemaphore().
 */
extern SDL_DECLSPEC FSDL_GPUTimelineSemaphore *SDLCALL FSDL_ImportGPUTimelineSemaphoreFD(FSDL_GPUDevice *device, int fd);

/**
 * \brief Import a platform-native external handle as a GPU timeline semaphore.
 * \param device ForkSDL GPU device.
 * \param handle Platform-native semaphore handle (e.g. Win32 NT HANDLE).
 * \return Newly imported FSDL_GPUTimelineSemaphore, or NULL on failure.
 * \pre \p device must be non-NULL.
 * \post Timeline semaphore wraps the imported sync object.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \c FSDL_GPUTimelineSemaphore* and must destroy it via FSDL_DestroyGPUTimelineSemaphore().
 */
extern SDL_DECLSPEC FSDL_GPUTimelineSemaphore *SDLCALL FSDL_ImportGPUTimelineSemaphoreHandle(FSDL_GPUDevice *device, Uint64 handle);

/**
 * \brief Add a timeline semaphore wait operation to a GPU command buffer submission.
 * \param command_buffer Active FSDL_GPUCommandBuffer.
 * \param sem Timeline semaphore to wait on.
 * \param value Timeline counter value to wait for.
 * \return true on success, false on failure.
 * \pre \p command_buffer and \p sem must be non-NULL.
 * \post Command buffer will wait on \p sem >= \p value before executing on the GPU.
 * \thread Command-buffer recording thread.
 * \ownership Does not take ownership of \p command_buffer or \p sem.
 */
extern SDL_DECLSPEC bool SDLCALL FSDL_AddGPUCommandBufferWaitSemaphore(FSDL_GPUCommandBuffer *command_buffer, FSDL_GPUTimelineSemaphore *sem, Uint64 value);

/**
 * \brief Add a timeline semaphore signal operation to a GPU command buffer submission.
 * \param command_buffer Active FSDL_GPUCommandBuffer.
 * \param sem Timeline semaphore to signal.
 * \param value Timeline counter value to signal upon completion.
 * \return true on success, false on failure.
 * \pre \p command_buffer and \p sem must be non-NULL.
 * \post Command buffer will signal \p sem to \p value when GPU execution completes.
 * \thread Command-buffer recording thread.
 * \ownership Does not take ownership of \p command_buffer or \p sem.
 */
extern SDL_DECLSPEC bool SDLCALL FSDL_AddGPUCommandBufferSignalSemaphore(FSDL_GPUCommandBuffer *command_buffer, FSDL_GPUTimelineSemaphore *sem, Uint64 value);

/**
 * \brief Query the current completed counter value of a GPU timeline semaphore.
 * \param device ForkSDL GPU device.
 * \param sem Timeline semaphore to query.
 * \param out_value Output pointer receiving the current counter value.
 * \return true on success, false on failure.
 * \pre \p device, \p sem, and \p out_value must be non-NULL.
 * \post \p *out_value receives the current timeline counter value.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Does not take ownership of \p device, \p sem, or \p out_value.
 */
extern SDL_DECLSPEC bool SDLCALL FSDL_GetGPUTimelineSemaphoreValue(FSDL_GPUDevice *device, FSDL_GPUTimelineSemaphore *sem, Uint64 *out_value);

/* ============================================================================
 * forksdl GPU Timestamp Query Extensions (aligned with SDL #11696)
 * ============================================================================ */

typedef struct FSDL_GPUQueryPool FSDL_GPUQueryPool;

typedef enum FSDL_GPUQueryType {
    FSDL_GPU_QUERYTYPE_TIMESTAMP = 0
} FSDL_GPUQueryType;

typedef struct FSDL_GPUQueryPoolCreateInfo {
    FSDL_GPUQueryType type;
    Uint32 count;
    SDL_PropertiesID props;
} FSDL_GPUQueryPoolCreateInfo;

/**
 * \brief Create a GPU query pool (e.g. for hardware timestamp queries).
 * \param device ForkSDL GPU device.
 * \param createinfo Query pool creation parameters (type and query count).
 * \return Newly created FSDL_GPUQueryPool, or NULL if unsupported or on failure.
 * \pre \p device and \p createinfo must be non-NULL; \p createinfo->count > 0.
 * \post Query pool is allocated and ready for reset/write on command buffers.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Caller owns the returned \c FSDL_GPUQueryPool* and must release it via FSDL_ReleaseGPUQueryPool().
 */
extern SDL_DECLSPEC FSDL_GPUQueryPool *SDLCALL FSDL_CreateGPUQueryPool(FSDL_GPUDevice *device, const FSDL_GPUQueryPoolCreateInfo *createinfo);

/**
 * \brief Release a GPU query pool created with FSDL_CreateGPUQueryPool().
 * \param device ForkSDL GPU device.
 * \param query_pool Query pool to release (NULL is a no-op).
 * \pre \p device must be non-NULL and no in-flight command buffers may reference \p query_pool.
 * \post Underlying GPU query resources are freed.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Consumes ownership of \p query_pool.
 */
extern SDL_DECLSPEC void SDLCALL FSDL_ReleaseGPUQueryPool(FSDL_GPUDevice *device, FSDL_GPUQueryPool *query_pool);

/**
 * \brief Reset a contiguous range of queries in a query pool on a command buffer.
 * \param command_buffer Active FSDL_GPUCommandBuffer (outside a render pass).
 * \param query_pool Query pool to reset.
 * \param first_query First query index to reset.
 * \param query_count Number of queries to reset.
 * \pre \p command_buffer and \p query_pool must be non-NULL; range must fit in pool.
 * \post Queries in [first_query, first_query + query_count) are reset on the GPU timeline.
 * \thread Command-buffer recording thread.
 * \ownership Does not take ownership of \p command_buffer or \p query_pool.
 */
extern SDL_DECLSPEC void SDLCALL FSDL_ResetGPUQueryPool(FSDL_GPUCommandBuffer *command_buffer, FSDL_GPUQueryPool *query_pool, Uint32 first_query,
                                                        Uint32 query_count);

/**
 * \brief Record a GPU hardware timestamp at the current position in the command buffer.
 * \param command_buffer Active FSDL_GPUCommandBuffer.
 * \param query_pool Timestamp query pool.
 * \param query_index Index within the query pool.
 * \pre \p command_buffer and \p query_pool must be non-NULL; \p query_index < pool count.
 * \post GPU writes its hardware timestamp to \p query_index when reaching this command.
 * \thread Command-buffer recording thread.
 * \ownership Does not take ownership of \p command_buffer or \p query_pool.
 */
extern SDL_DECLSPEC void SDLCALL FSDL_WriteGPUTimestamp(FSDL_GPUCommandBuffer *command_buffer, FSDL_GPUQueryPool *query_pool, Uint32 query_index);

/**
 * \brief Read resolved GPU timestamp query results in nanoseconds without blocking.
 * \param device ForkSDL GPU device.
 * \param query_pool Timestamp query pool.
 * \param first_query First query index to read.
 * \param query_count Number of queries to read.
 * \param out_timestamps_ns Output array of at least \p query_count Uint64 nanoseconds.
 * \return true if all requested query results are ready and written to \p out_timestamps_ns, false if still pending or unsupported.
 * \pre \p device, \p query_pool, and \p out_timestamps_ns must be non-NULL.
 * \post On true return, \p out_timestamps_ns[0..query_count-1] contain GPU timestamps in nanoseconds.
 * \thread Thread-safe (per ForkSDL GPU device rules).
 * \ownership Does not take ownership of any parameter.
 */
extern SDL_DECLSPEC bool SDLCALL FSDL_GetGPUTimestampQueryResults(FSDL_GPUDevice *device, FSDL_GPUQueryPool *query_pool, Uint32 first_query,
                                                                  Uint32 query_count, Uint64 *out_timestamps_ns);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* FSDL_gpu_ext_h_ */
