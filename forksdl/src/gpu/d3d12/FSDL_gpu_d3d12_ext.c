/*
 * ForkSDL D3D12 external-sharing extensions (Shared NT HANDLE & ID3D12Fence).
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
 * Included by SDL_gpu_d3d12.c to keep upstream diffs minimal.
 */

typedef struct D3D12TimelineSemaphore
{
    ID3D12Fence *fence;
} D3D12TimelineSemaphore;

static void D3D12_INTERNAL_InitExternalTextureViews(
    D3D12Renderer *renderer,
    D3D12Texture *tex,
    FSDL_GPUTextureFormat format,
    FSDL_GPUTextureUsageFlags usage,
    Uint32 plane)
{
    DXGI_FORMAT viewFormat = SDLToD3D12_TextureFormat[format];

    tex->subresources[0].parent = tex;
    tex->subresources[0].layer = 0;
    tex->subresources[0].level = 0;
    tex->subresources[0].depth = 1;
    tex->subresources[0].index = 0;

    if (usage & (FSDL_GPU_TEXTUREUSAGE_SAMPLER |
                 FSDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ |
                 FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ)) {
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc;
        SDL_zero(srvDesc);
        D3D12_INTERNAL_AssignStagingDescriptorHandle(
            renderer,
            D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
            &tex->srvHandle);
        srvDesc.Format = viewFormat;
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Texture2D.MipLevels = 1;
        srvDesc.Texture2D.MostDetailedMip = 0;
        srvDesc.Texture2D.PlaneSlice = plane;
        srvDesc.Texture2D.ResourceMinLODClamp = 0;
        ID3D12Device_CreateShaderResourceView(
            renderer->device,
            tex->resource,
            &srvDesc,
            tex->srvHandle.cpuHandle);
    }

    if (usage & FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET) {
        D3D12_RENDER_TARGET_VIEW_DESC rtvDesc;
        SDL_zero(rtvDesc);
        tex->subresources[0].rtvHandles =
            (D3D12StagingDescriptor *)SDL_calloc(1, sizeof(D3D12StagingDescriptor));
        D3D12_INTERNAL_AssignStagingDescriptorHandle(
            renderer,
            D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
            &tex->subresources[0].rtvHandles[0]);
        rtvDesc.Format = viewFormat;
        rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        rtvDesc.Texture2D.MipSlice = 0;
        rtvDesc.Texture2D.PlaneSlice = plane;
        ID3D12Device_CreateRenderTargetView(
            renderer->device,
            tex->resource,
            &rtvDesc,
            tex->subresources[0].rtvHandles[0].cpuHandle);
    }

    if (usage & (FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE |
                 FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE)) {
        D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc;
        SDL_zero(uavDesc);
        D3D12_INTERNAL_AssignStagingDescriptorHandle(
            renderer,
            D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
            &tex->subresources[0].uavHandle);
        uavDesc.Format = viewFormat;
        uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        uavDesc.Texture2D.MipSlice = 0;
        uavDesc.Texture2D.PlaneSlice = plane;
        ID3D12Device_CreateUnorderedAccessView(
            renderer->device,
            tex->resource,
            NULL,
            &uavDesc,
            tex->subresources[0].uavHandle.cpuHandle);
    }
}

static FSDL_GPUTexture *D3D12_CreateExportableTexture(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUTextureCreateInfo *createinfo)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    if (!renderer || !renderer->device || !createinfo) {
        return NULL;
    }

    DXGI_FORMAT dxgiFormat = SDLToD3D12_TextureFormat[createinfo->format];
    if (dxgiFormat == DXGI_FORMAT_UNKNOWN) {
        SDL_SetError("Unsupported texture format for D3D12 exportable texture");
        return NULL;
    }

    D3D12_HEAP_PROPERTIES heapProps;
    SDL_zero(heapProps);
    heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC resDesc;
    SDL_zero(resDesc);
    resDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resDesc.Width = createinfo->width;
    resDesc.Height = createinfo->height;
    resDesc.DepthOrArraySize = 1;
    resDesc.MipLevels = 1;
    resDesc.Format = dxgiFormat;
    resDesc.SampleDesc.Count = 1;
    resDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS;
    if (createinfo->usage & FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET) {
        resDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    }
    if (createinfo->usage & (FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE |
                             FSDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ |
                             FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ)) {
        resDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    }

    ID3D12Resource *resource = NULL;
    HRESULT hr = ID3D12Device_CreateCommittedResource(
        renderer->device,
        &heapProps,
        D3D12_HEAP_FLAG_SHARED,
        &resDesc,
        D3D12_RESOURCE_STATE_COMMON,
        NULL,
        D3D_GUID(D3D_IID_ID3D12Resource),
        (void **)&resource);
    if (FAILED(hr) || !resource) {
        SDL_SetError("D3D12 CreateCommittedResource(HEAP_FLAG_SHARED) failed: 0x%08lX", (unsigned long)hr);
        return NULL;
    }

    D3D12Texture *tex = (D3D12Texture *)SDL_calloc(1, sizeof(D3D12Texture));
    tex->resource = resource;
    tex->subresourceCount = 1;
    tex->subresources = (D3D12TextureSubresource *)SDL_calloc(1, sizeof(D3D12TextureSubresource));
    SDL_SetAtomicInt(&tex->referenceCount, 0);
    D3D12_INTERNAL_InitExternalTextureViews(renderer, tex, createinfo->format, createinfo->usage, 0);

    D3D12TextureContainer *container = (D3D12TextureContainer *)SDL_calloc(1, sizeof(D3D12TextureContainer));
    container->header.info = *createinfo;
    container->canBeCycled = false;
    container->activeTexture = tex;
    container->textureCapacity = 1;
    container->textureCount = 1;
    container->textures = (D3D12Texture **)SDL_malloc(sizeof(D3D12Texture *));
    container->textures[0] = tex;
    tex->container = container;

    return (FSDL_GPUTexture *)container;
}

static bool D3D12_ExportTextureHandle(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTexture *texture,
    Uint64 *out_handle,
    Uint32 *out_stride,
    Uint64 *out_size,
    Uint64 *out_modifier)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    D3D12TextureContainer *container = (D3D12TextureContainer *)texture;
    if (!renderer || !renderer->device || !container || !container->activeTexture || !container->activeTexture->resource || !out_handle) {
        return false;
    }

    HANDLE sharedHandle = NULL;
    HRESULT hr = ID3D12Device_CreateSharedHandle(
        renderer->device,
        (ID3D12DeviceChild *)container->activeTexture->resource,
        NULL,
        GENERIC_ALL,
        NULL,
        &sharedHandle);
    if (FAILED(hr) || !sharedHandle) {
        SDL_SetError("D3D12 CreateSharedHandle(texture) failed: 0x%08lX", (unsigned long)hr);
        return false;
    }

    *out_handle = (Uint64)(uintptr_t)sharedHandle;
    if (out_stride) *out_stride = container->header.info.width * 4;
    if (out_size) *out_size = (Uint64)container->header.info.width * container->header.info.height * 4;
    if (out_modifier) *out_modifier = 0;
    return true;
}

static FSDL_GPUTexture *D3D12_ImportTextureHandle(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUExternalHandleImportInfo *info)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    if (!renderer || !renderer->device || !info || info->handle == 0 ||
        info->width == 0 || info->height == 0) {
        return NULL;
    }

    ID3D12Resource *resource = NULL;
    HRESULT hr = ID3D12Device_OpenSharedHandle(
        renderer->device,
        (HANDLE)(uintptr_t)info->handle,
        D3D_GUID(D3D_IID_ID3D12Resource),
        (void **)&resource);
    if (FAILED(hr) || !resource) {
        SDL_SetError("D3D12 OpenSharedHandle(texture) failed: 0x%08lX", (unsigned long)hr);
        return NULL;
    }

    D3D12Texture *tex = (D3D12Texture *)SDL_calloc(1, sizeof(D3D12Texture));
    tex->resource = resource;
    tex->subresourceCount = 1;
    tex->subresources = (D3D12TextureSubresource *)SDL_calloc(1, sizeof(D3D12TextureSubresource));
    SDL_SetAtomicInt(&tex->referenceCount, 0);
    D3D12_INTERNAL_InitExternalTextureViews(renderer, tex, info->format, info->usage, info->plane);

    D3D12TextureContainer *container = (D3D12TextureContainer *)SDL_calloc(1, sizeof(D3D12TextureContainer));
    container->header.info.type = FSDL_GPU_TEXTURETYPE_2D;
    container->header.info.format = info->format;
    container->header.info.usage = info->usage;
    container->header.info.width = info->width;
    container->header.info.height = info->height;
    container->header.info.layer_count_or_depth = 1;
    container->header.info.num_levels = 1;
    container->header.info.sample_count = FSDL_GPU_SAMPLECOUNT_1;
    container->canBeCycled = false;
    container->activeTexture = tex;
    container->textureCapacity = 1;
    container->textureCount = 1;
    container->textures = (D3D12Texture **)SDL_malloc(sizeof(D3D12Texture *));
    container->textures[0] = tex;
    tex->container = container;

    return (FSDL_GPUTexture *)container;
}

static FSDL_GPUTimelineSemaphore *D3D12_CreateTimelineSemaphore(
    FSDL_GPURenderer *driverData,
    Uint64 initial_value)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    if (!renderer || !renderer->device) return NULL;

    ID3D12Fence *fence = NULL;
    HRESULT hr = ID3D12Device_CreateFence(
        renderer->device,
        initial_value,
        D3D12_FENCE_FLAG_SHARED,
        D3D_GUID(D3D_IID_ID3D12Fence),
        (void **)&fence);
    if (FAILED(hr) || !fence) {
        SDL_SetError("D3D12 CreateFence(FENCE_FLAG_SHARED) failed: 0x%08lX", (unsigned long)hr);
        return NULL;
    }

    D3D12TimelineSemaphore *sem = (D3D12TimelineSemaphore *)SDL_calloc(1, sizeof(D3D12TimelineSemaphore));
    sem->fence = fence;
    return (FSDL_GPUTimelineSemaphore *)sem;
}

static void D3D12_DestroyTimelineSemaphore(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem)
{
    (void)driverData;
    D3D12TimelineSemaphore *dSem = (D3D12TimelineSemaphore *)sem;
    if (!dSem) return;
    if (dSem->fence) {
        ID3D12Fence_Release(dSem->fence);
    }
    SDL_free(dSem);
}

static bool D3D12_ExportTimelineSemaphoreHandle(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 *out_handle)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    D3D12TimelineSemaphore *dSem = (D3D12TimelineSemaphore *)sem;
    if (!renderer || !renderer->device || !dSem || !dSem->fence || !out_handle) return false;

    HANDLE sharedHandle = NULL;
    HRESULT hr = ID3D12Device_CreateSharedHandle(
        renderer->device,
        (ID3D12DeviceChild *)dSem->fence,
        NULL,
        GENERIC_ALL,
        NULL,
        &sharedHandle);
    if (FAILED(hr) || !sharedHandle) {
        SDL_SetError("D3D12 CreateSharedHandle(fence) failed: 0x%08lX", (unsigned long)hr);
        return false;
    }

    *out_handle = (Uint64)(uintptr_t)sharedHandle;
    return true;
}

static bool D3D12_AddCommandBufferWaitSemaphore(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 value)
{
    D3D12CommandBuffer *cb = (D3D12CommandBuffer *)commandBuffer;
    D3D12TimelineSemaphore *dSem = (D3D12TimelineSemaphore *)sem;
    if (!cb || !dSem || !dSem->fence) return false;

    if (cb->waitFenceCount == cb->waitFenceCapacity) {
        cb->waitFenceCapacity += 4;
        cb->waitFences = (ID3D12Fence **)SDL_realloc(cb->waitFences, cb->waitFenceCapacity * sizeof(ID3D12Fence *));
        cb->waitFenceValues = (Uint64 *)SDL_realloc(cb->waitFenceValues, cb->waitFenceCapacity * sizeof(Uint64));
    }
    cb->waitFences[cb->waitFenceCount] = dSem->fence;
    cb->waitFenceValues[cb->waitFenceCount] = value;
    cb->waitFenceCount += 1;
    return true;
}

static bool D3D12_AddCommandBufferSignalSemaphore(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 value)
{
    D3D12CommandBuffer *cb = (D3D12CommandBuffer *)commandBuffer;
    D3D12TimelineSemaphore *dSem = (D3D12TimelineSemaphore *)sem;
    if (!cb || !dSem || !dSem->fence) return false;

    if (cb->signalFenceCount == cb->signalFenceCapacity) {
        cb->signalFenceCapacity += 4;
        cb->signalFences = (ID3D12Fence **)SDL_realloc(cb->signalFences, cb->signalFenceCapacity * sizeof(ID3D12Fence *));
        cb->signalFenceValues = (Uint64 *)SDL_realloc(cb->signalFenceValues, cb->signalFenceCapacity * sizeof(Uint64));
    }
    cb->signalFences[cb->signalFenceCount] = dSem->fence;
    cb->signalFenceValues[cb->signalFenceCount] = value;
    cb->signalFenceCount += 1;
    return true;
}

static FSDL_GPUTimelineSemaphore *D3D12_ImportTimelineSemaphoreHandle(
    FSDL_GPURenderer *driverData,
    Uint64 handle)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    if (!renderer || !renderer->device || handle == 0) return NULL;

    ID3D12Fence *fence = NULL;
    HRESULT hr = ID3D12Device_OpenSharedHandle(
        renderer->device,
        (HANDLE)(uintptr_t)handle,
        D3D_GUID(D3D_IID_ID3D12Fence),
        (void **)&fence);
    if (FAILED(hr) || !fence) {
        SDL_SetError("D3D12 OpenSharedHandle(fence) failed: 0x%08lX", (unsigned long)hr);
        return NULL;
    }

    D3D12TimelineSemaphore *sem = (D3D12TimelineSemaphore *)SDL_calloc(1, sizeof(D3D12TimelineSemaphore));
    sem->fence = fence;
    return (FSDL_GPUTimelineSemaphore *)sem;
}

static bool D3D12_GetTimelineSemaphoreValue(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 *out_value)
{
    (void)driverData;
    D3D12TimelineSemaphore *dSem = (D3D12TimelineSemaphore *)sem;
    if (!dSem || !dSem->fence || !out_value) return false;
    *out_value = (Uint64)ID3D12Fence_GetCompletedValue(dSem->fence);
    return true;
}

static const IID D3D_IID_ID3D12QueryHeap = { 0x0d9658ae, 0xed45, 0x469e, { 0xa6, 0x1d, 0x97, 0x0e, 0xc5, 0x83, 0xca, 0xb4 } };

typedef struct D3D12QueryPool {
    ID3D12QueryHeap *heap;
    ID3D12Resource *readback;
    Uint64 *mapped;
    Uint32 count;
    Uint64 frequency;
} D3D12QueryPool;

static FSDL_GPUQueryPool *D3D12_CreateQueryPool(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUQueryPoolCreateInfo *createinfo)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    if (!renderer || !renderer->device || !renderer->commandQueue || !createinfo || createinfo->count == 0) {
        return NULL;
    }
    if (createinfo->type != FSDL_GPU_QUERYTYPE_TIMESTAMP) {
        SDL_SetError("Unsupported FSDL_GPUQueryType: %d", (int)createinfo->type);
        return NULL;
    }

    UINT64 freq = 0;
    if (FAILED(ID3D12CommandQueue_GetTimestampFrequency(renderer->commandQueue, &freq)) || freq == 0) {
        SDL_SetError("D3D12 GetTimestampFrequency failed");
        return NULL;
    }

    D3D12_QUERY_HEAP_DESC qdesc;
    SDL_zero(qdesc);
    qdesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    qdesc.Count = createinfo->count;

    ID3D12QueryHeap *heap = NULL;
    HRESULT hr = ID3D12Device_CreateQueryHeap(renderer->device, &qdesc, D3D_GUID(D3D_IID_ID3D12QueryHeap), (void **)&heap);
    if (FAILED(hr) || !heap) {
        SDL_SetError("D3D12 CreateQueryHeap failed: 0x%08lX", (unsigned long)hr);
        return NULL;
    }

    D3D12_HEAP_PROPERTIES hp;
    SDL_zero(hp);
    hp.Type = D3D12_HEAP_TYPE_READBACK;

    D3D12_RESOURCE_DESC rdesc;
    SDL_zero(rdesc);
    rdesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rdesc.Width = (UINT64)createinfo->count * sizeof(Uint64);
    rdesc.Height = 1;
    rdesc.DepthOrArraySize = 1;
    rdesc.MipLevels = 1;
    rdesc.SampleDesc.Count = 1;
    rdesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    ID3D12Resource *readback = NULL;
    hr = ID3D12Device_CreateCommittedResource(
        renderer->device, &hp, D3D12_HEAP_FLAG_NONE, &rdesc,
        D3D12_RESOURCE_STATE_COPY_DEST, NULL,
        D3D_GUID(D3D_IID_ID3D12Resource), (void **)&readback);
    if (FAILED(hr) || !readback) {
        ID3D12QueryHeap_Release(heap);
        SDL_SetError("D3D12 CreateCommittedResource(readback) failed: 0x%08lX", (unsigned long)hr);
        return NULL;
    }

    void *mapped = NULL;
    hr = ID3D12Resource_Map(readback, 0, NULL, &mapped);
    if (FAILED(hr) || !mapped) {
        ID3D12Resource_Release(readback);
        ID3D12QueryHeap_Release(heap);
        SDL_SetError("D3D12 Resource Map(readback) failed: 0x%08lX", (unsigned long)hr);
        return NULL;
    }
    SDL_memset(mapped, 0, (size_t)createinfo->count * sizeof(Uint64));

    D3D12QueryPool *qp = (D3D12QueryPool *)SDL_calloc(1, sizeof(D3D12QueryPool));
    qp->heap = heap;
    qp->readback = readback;
    qp->mapped = (Uint64 *)mapped;
    qp->count = createinfo->count;
    qp->frequency = (Uint64)freq;
    return (FSDL_GPUQueryPool *)qp;
}

static void D3D12_ReleaseQueryPool(
    FSDL_GPURenderer *driverData,
    FSDL_GPUQueryPool *query_pool)
{
    (void)driverData;
    D3D12QueryPool *qp = (D3D12QueryPool *)query_pool;
    if (!qp) return;
    if (qp->readback) {
        ID3D12Resource_Unmap(qp->readback, 0, NULL);
        ID3D12Resource_Release(qp->readback);
    }
    if (qp->heap) {
        ID3D12QueryHeap_Release(qp->heap);
    }
    SDL_free(qp);
}

static void D3D12_ResetQueryPool(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUQueryPool *query_pool,
    Uint32 first_query,
    Uint32 query_count)
{
    (void)commandBuffer;
    D3D12QueryPool *qp = (D3D12QueryPool *)query_pool;
    if (!qp || !qp->mapped || first_query + query_count > qp->count) return;
    SDL_memset(&qp->mapped[first_query], 0, (size_t)query_count * sizeof(Uint64));
}

static void D3D12_WriteTimestamp(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUQueryPool *query_pool,
    Uint32 query_index)
{
    D3D12CommandBuffer *cb = (D3D12CommandBuffer *)commandBuffer;
    D3D12QueryPool *qp = (D3D12QueryPool *)query_pool;
    if (!cb || !cb->graphicsCommandList || !qp || query_index >= qp->count) return;
    ID3D12GraphicsCommandList_EndQuery(cb->graphicsCommandList, qp->heap, D3D12_QUERY_TYPE_TIMESTAMP, query_index);
    ID3D12GraphicsCommandList_ResolveQueryData(
        cb->graphicsCommandList, qp->heap, D3D12_QUERY_TYPE_TIMESTAMP, query_index, 1,
        qp->readback, (UINT64)query_index * sizeof(Uint64));
}

static bool D3D12_GetTimestampQueryResults(
    FSDL_GPURenderer *driverData,
    FSDL_GPUQueryPool *query_pool,
    Uint32 first_query,
    Uint32 query_count,
    Uint64 *out_timestamps_ns)
{
    (void)driverData;
    D3D12QueryPool *qp = (D3D12QueryPool *)query_pool;
    if (!qp || !qp->mapped || !out_timestamps_ns || first_query + query_count > qp->count || qp->frequency == 0) {
        return false;
    }
    double scale = 1e9 / (double)qp->frequency;
    for (Uint32 i = 0; i < query_count; ++i) {
        Uint64 raw = qp->mapped[first_query + i];
        if (raw == 0) {
            return false;
        }
        out_timestamps_ns[i] = (Uint64)((double)raw * scale);
    }
    return true;
}
