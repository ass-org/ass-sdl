/*
 * ForkSDL Metal external-sharing extensions (IOSurface & MTLSharedEvent).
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
 * Included by SDL_gpu_metal.m to keep upstream diffs minimal.
 */

#import <IOSurface/IOSurface.h>

typedef struct MetalTimelineSemaphore
{
    id<MTLSharedEvent> event;
} MetalTimelineSemaphore;

static FSDL_GPUTexture *METAL_CreateExportableTexture(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUTextureCreateInfo *createinfo)
{
    @autoreleasepool {
        MetalRenderer *renderer = (MetalRenderer *)driverData;
        if (!renderer || !createinfo) {
            return NULL;
        }

        MTLPixelFormat pixelFormat = SDLToMetal_TextureFormat(createinfo->format);
        if (pixelFormat == MTLPixelFormatInvalid) {
            SDL_SetError("Unsupported texture format for Metal exportable texture");
            return NULL;
        }

        uint32_t bpp = 4;
        uint32_t cvPixelFormat = 'BGRA';
        if (createinfo->format == FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM ||
            createinfo->format == FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB) {
            cvPixelFormat = 'RGBA';
        }

        size_t bytesPerRow = (size_t)createinfo->width * bpp;
        NSDictionary *surfaceProps = @{
            (id)kIOSurfaceWidth: @(createinfo->width),
            (id)kIOSurfaceHeight: @(createinfo->height),
            (id)kIOSurfaceBytesPerElement: @(bpp),
            (id)kIOSurfaceBytesPerRow: @(bytesPerRow),
            (id)kIOSurfaceAllocSize: @(bytesPerRow * createinfo->height),
            (id)kIOSurfacePixelFormat: @(cvPixelFormat),
            (id)kIOSurfaceIsGlobal: @YES
        };
        IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)surfaceProps);
        if (!surface) {
            SDL_SetError("IOSurfaceCreate failed");
            return NULL;
        }

        MTLTextureDescriptor *desc = [MTLTextureDescriptor
            texture2DDescriptorWithPixelFormat:pixelFormat
                                         width:createinfo->width
                                        height:createinfo->height
                                     mipmapped:NO];
        desc.storageMode = MTLStorageModeShared;
        MTLTextureUsage usage = MTLTextureUsageShaderRead;
        if (createinfo->usage & FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET) {
            usage |= MTLTextureUsageRenderTarget;
        }
        if (createinfo->usage & (FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE |
                                 FSDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ |
                                 FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ)) {
            usage |= MTLTextureUsageShaderWrite;
        }
        desc.usage = usage;

        id<MTLTexture> mtlTex = [renderer->device newTextureWithDescriptor:desc
                                                                 iosurface:surface
                                                                     plane:0];
        CFRelease(surface);
        if (!mtlTex) {
            SDL_SetError("newTextureWithDescriptor:iosurface:plane: failed");
            return NULL;
        }

        MetalTexture *tex = (MetalTexture *)SDL_calloc(1, sizeof(MetalTexture));
        tex->handle = mtlTex;
        SDL_SetAtomicInt(&tex->referenceCount, 0);

        MetalTextureContainer *container = (MetalTextureContainer *)SDL_calloc(1, sizeof(MetalTextureContainer));
        container->header.info = *createinfo;
        container->canBeCycled = 0;
        container->activeTexture = tex;
        container->textureCapacity = 1;
        container->textureCount = 1;
        container->textures = (MetalTexture **)SDL_malloc(sizeof(MetalTexture *));
        container->textures[0] = tex;

        return (FSDL_GPUTexture *)container;
    }
}

static bool METAL_ExportTextureHandle(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTexture *texture,
    Uint64 *out_handle,
    Uint32 *out_stride,
    Uint64 *out_size,
    Uint64 *out_modifier)
{
    (void)driverData;
    MetalTextureContainer *container = (MetalTextureContainer *)texture;
    if (!container || !container->activeTexture || !container->activeTexture->handle || !out_handle) {
        return false;
    }
    IOSurfaceRef surface = container->activeTexture->handle.iosurface;
    if (!surface) {
        SDL_SetError("MTLTexture has no backing IOSurface");
        return false;
    }
    *out_handle = (Uint64)IOSurfaceGetID(surface);
    if (out_stride) *out_stride = (Uint32)IOSurfaceGetBytesPerRow(surface);
    if (out_size) *out_size = (Uint64)IOSurfaceGetAllocSize(surface);
    if (out_modifier) *out_modifier = 0;
    return true;
}

static FSDL_GPUTexture *METAL_ImportTextureHandle(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUExternalHandleImportInfo *info)
{
    @autoreleasepool {
        MetalRenderer *renderer = (MetalRenderer *)driverData;
        if (!renderer || !info || info->handle == 0 || info->width == 0 || info->height == 0) {
            return NULL;
        }

        MTLPixelFormat pixelFormat = SDLToMetal_TextureFormat(info->format);
        if (pixelFormat == MTLPixelFormatInvalid) {
            SDL_SetError("Unsupported texture format for Metal IOSurface import");
            return NULL;
        }

        IOSurfaceRef surface = info->is_iosurface_id
            ? IOSurfaceLookup((IOSurfaceID)(uint32_t)info->handle)
            : (IOSurfaceRef)(uintptr_t)info->handle;
        if (!surface) {
            SDL_SetError("Failed to resolve IOSurface for Metal import");
            return NULL;
        }

        MTLTextureDescriptor *desc = [MTLTextureDescriptor
            texture2DDescriptorWithPixelFormat:pixelFormat
                                         width:info->width
                                        height:info->height
                                     mipmapped:NO];
        desc.storageMode = MTLStorageModeShared;
        MTLTextureUsage usage = MTLTextureUsageShaderRead;
        if (info->usage & FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET) {
            usage |= MTLTextureUsageRenderTarget;
        }
        if (info->usage & (FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE |
                           FSDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ |
                           FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ)) {
            usage |= MTLTextureUsageShaderWrite;
        }
        desc.usage = usage;

        id<MTLTexture> mtlTex = [renderer->device newTextureWithDescriptor:desc
                                                                 iosurface:surface
                                                                     plane:info->plane];
        if (info->is_iosurface_id) {
            CFRelease(surface);
        }
        if (!mtlTex) {
            SDL_SetError("newTextureWithDescriptor:iosurface:plane: failed on import");
            return NULL;
        }

        MetalTexture *tex = (MetalTexture *)SDL_calloc(1, sizeof(MetalTexture));
        tex->handle = mtlTex;
        SDL_SetAtomicInt(&tex->referenceCount, 0);

        MetalTextureContainer *container = (MetalTextureContainer *)SDL_calloc(1, sizeof(MetalTextureContainer));
        container->header.info.type = FSDL_GPU_TEXTURETYPE_2D;
        container->header.info.format = info->format;
        container->header.info.usage = info->usage;
        container->header.info.width = info->width;
        container->header.info.height = info->height;
        container->header.info.layer_count_or_depth = 1;
        container->header.info.num_levels = 1;
        container->header.info.sample_count = FSDL_GPU_SAMPLECOUNT_1;
        container->canBeCycled = 0;
        container->activeTexture = tex;
        container->textureCapacity = 1;
        container->textureCount = 1;
        container->textures = (MetalTexture **)SDL_malloc(sizeof(MetalTexture *));
        container->textures[0] = tex;

        return (FSDL_GPUTexture *)container;
    }
}

static FSDL_GPUTimelineSemaphore *METAL_CreateTimelineSemaphore(
    FSDL_GPURenderer *driverData,
    Uint64 initial_value)
{
    MetalRenderer *renderer = (MetalRenderer *)driverData;
    if (!renderer || !renderer->device) return NULL;
    if (@available(macOS 10.14, *)) {
        id<MTLSharedEvent> ev = [renderer->device newSharedEvent];
        if (!ev) return NULL;
        ev.signaledValue = initial_value;
        MetalTimelineSemaphore *sem = (MetalTimelineSemaphore *)SDL_calloc(1, sizeof(MetalTimelineSemaphore));
        sem->event = ev;
        return (FSDL_GPUTimelineSemaphore *)sem;
    }
    return NULL;
}

static void METAL_DestroyTimelineSemaphore(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem)
{
    (void)driverData;
    MetalTimelineSemaphore *mSem = (MetalTimelineSemaphore *)sem;
    if (!mSem) return;
    mSem->event = nil;
    SDL_free(mSem);
}

static bool METAL_ExportTimelineSemaphoreHandle(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 *out_handle)
{
    (void)driverData;
    MetalTimelineSemaphore *mSem = (MetalTimelineSemaphore *)sem;
    if (!mSem || !mSem->event || !out_handle) return false;
    /* Note: Cross-process MTLSharedEventHandle requires XPC/NSKeyedArchiver;
     * expose Mach-serializable handle pointer or 0 when local. */
    *out_handle = (Uint64)(uintptr_t)mSem->event;
    return true;
}

static bool METAL_AddCommandBufferWaitSemaphore(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 value)
{
    MetalCommandBuffer *cb = (MetalCommandBuffer *)commandBuffer;
    MetalTimelineSemaphore *mSem = (MetalTimelineSemaphore *)sem;
    if (!cb || !cb->handle || !mSem || !mSem->event) return false;
    if (@available(macOS 10.14, *)) {
        [cb->handle encodeWaitForEvent:mSem->event value:value];
        return true;
    }
    return false;
}

static bool METAL_AddCommandBufferSignalSemaphore(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 value)
{
    MetalCommandBuffer *cb = (MetalCommandBuffer *)commandBuffer;
    MetalTimelineSemaphore *mSem = (MetalTimelineSemaphore *)sem;
    if (!cb || !cb->handle || !mSem || !mSem->event) return false;
    if (@available(macOS 10.14, *)) {
        [cb->handle encodeSignalEvent:mSem->event value:value];
        return true;
    }
    return false;
}

static FSDL_GPUTimelineSemaphore *METAL_ImportTimelineSemaphoreHandle(
    FSDL_GPURenderer *driverData,
    Uint64 handle)
{
    (void)driverData;
    if (handle == 0) return NULL;
    if (@available(macOS 10.14, *)) {
        id<MTLSharedEvent> ev = (__bridge id<MTLSharedEvent>)(void *)(uintptr_t)handle;
        if (!ev) return NULL;
        MetalTimelineSemaphore *sem = (MetalTimelineSemaphore *)SDL_calloc(1, sizeof(MetalTimelineSemaphore));
        sem->event = ev;
        return (FSDL_GPUTimelineSemaphore *)sem;
    }
    return NULL;
}

static bool METAL_GetTimelineSemaphoreValue(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 *out_value)
{
    (void)driverData;
    MetalTimelineSemaphore *mSem = (MetalTimelineSemaphore *)sem;
    if (!mSem || !mSem->event || !out_value) return false;
    if (@available(macOS 10.14, *)) {
        *out_value = mSem->event.signaledValue;
        return true;
    }
    return false;
}

typedef struct MetalQueryPool {
    id<MTLCounterSampleBuffer> sampleBuffer API_AVAILABLE(macos(10.15));
    Uint32 count;
} MetalQueryPool;

static FSDL_GPUQueryPool *METAL_CreateQueryPool(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUQueryPoolCreateInfo *createinfo)
{
    MetalRenderer *renderer = (MetalRenderer *)driverData;
    if (!renderer || !renderer->device || !createinfo || createinfo->count == 0) {
        return NULL;
    }
    if (createinfo->type != FSDL_GPU_QUERYTYPE_TIMESTAMP) {
        return NULL;
    }
    if (@available(macOS 10.15, *)) {
        id<MTLCounterSet> tsSet = nil;
        for (id<MTLCounterSet> cs in renderer->device.counterSets) {
            if ([cs.name isEqualToString:MTLCommonCounterSetTimestamp]) {
                tsSet = cs;
                break;
            }
        }
        if (!tsSet) {
            return NULL;
        }
        MTLCounterSampleBufferDescriptor *desc = [MTLCounterSampleBufferDescriptor new];
        desc.counterSet = tsSet;
        desc.storageMode = MTLStorageModeShared;
        desc.sampleCount = createinfo->count;
        NSError *err = nil;
        id<MTLCounterSampleBuffer> buf = [renderer->device newCounterSampleBufferWithDescriptor:desc error:&err];
        if (!buf) {
            return NULL;
        }
        MetalQueryPool *qp = (MetalQueryPool *)SDL_calloc(1, sizeof(MetalQueryPool));
        qp->sampleBuffer = buf;
        qp->count = createinfo->count;
        return (FSDL_GPUQueryPool *)qp;
    }
    return NULL;
}

static void METAL_ReleaseQueryPool(
    FSDL_GPURenderer *driverData,
    FSDL_GPUQueryPool *query_pool)
{
    (void)driverData;
    MetalQueryPool *qp = (MetalQueryPool *)query_pool;
    if (!qp) return;
    if (@available(macOS 10.15, *)) {
        qp->sampleBuffer = nil;
    }
    SDL_free(qp);
}

static void METAL_ResetQueryPool(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUQueryPool *query_pool,
    Uint32 first_query,
    Uint32 query_count)
{
    (void)commandBuffer;
    (void)query_pool;
    (void)first_query;
    (void)query_count;
}

static void METAL_WriteTimestamp(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUQueryPool *query_pool,
    Uint32 query_index)
{
    MetalCommandBuffer *cb = (MetalCommandBuffer *)commandBuffer;
    MetalQueryPool *qp = (MetalQueryPool *)query_pool;
    if (!cb || !cb->handle || !qp || query_index >= qp->count) return;
    if (@available(macOS 10.15, *)) {
        if ([cb->handle.device supportsCounterSampling:MTLCounterSamplingPointAtBlitBoundary]) {
            id<MTLBlitCommandEncoder> blit = [cb->handle blitCommandEncoder];
            if (blit) {
                [blit sampleCountersInBuffer:qp->sampleBuffer atSampleIndex:query_index withBarrier:YES];
                [blit endEncoding];
            }
        }
    }
}

static bool METAL_GetTimestampQueryResults(
    FSDL_GPURenderer *driverData,
    FSDL_GPUQueryPool *query_pool,
    Uint32 first_query,
    Uint32 query_count,
    Uint64 *out_timestamps_ns)
{
    (void)driverData;
    MetalQueryPool *qp = (MetalQueryPool *)query_pool;
    if (!qp || !out_timestamps_ns || first_query + query_count > qp->count) return false;
    if (@available(macOS 10.15, *)) {
        NSData *data = [qp->sampleBuffer resolveCounterRange:NSMakeRange(first_query, query_count)];
        if (!data || data.length < (NSUInteger)query_count * sizeof(MTLCounterResultTimestamp)) {
            return false;
        }
        const MTLCounterResultTimestamp *ts = (const MTLCounterResultTimestamp *)data.bytes;
        for (Uint32 i = 0; i < query_count; ++i) {
            if (ts[i].timestamp == MTLCounterErrorValue) {
                return false;
            }
            out_timestamps_ns[i] = (Uint64)ts[i].timestamp;
        }
        return true;
    }
    return false;
}
