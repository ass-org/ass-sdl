/*
 * ForkSDL Vulkan external-sharing extensions (DMA-BUF & Timeline Semaphores).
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
 * Included by SDL_gpu_vulkan.c to keep upstream diffs minimal.
 */

#ifndef SDL_PLATFORM_WIN32
#include <unistd.h>
#endif

typedef struct VulkanTimelineSemaphore
{
    VkSemaphore semaphore;
} VulkanTimelineSemaphore;

static FSDL_GPUTexture *VULKAN_CreateExportableTexture(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUTextureCreateInfo *createinfo)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    if (!renderer || !renderer->externalSharing || !createinfo) {
        return NULL;
    }

    VulkanTexture *texture = (VulkanTexture *)SDL_calloc(1, sizeof(VulkanTexture));
    if (!texture) {
        return NULL;
    }

    texture->depth = 1;
    texture->levelCount = 1;
    texture->layerCount = 1;
    texture->type = FSDL_GPU_TEXTURETYPE_2D;
    texture->aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
    texture->usage = createinfo->usage;
    texture->swizzle.r = VK_COMPONENT_SWIZZLE_IDENTITY;
    texture->swizzle.g = VK_COMPONENT_SWIZZLE_IDENTITY;
    texture->swizzle.b = VK_COMPONENT_SWIZZLE_IDENTITY;
    texture->swizzle.a = VK_COMPONENT_SWIZZLE_IDENTITY;

    VkImageUsageFlags vkUsageFlags = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (createinfo->usage & FSDL_GPU_TEXTUREUSAGE_SAMPLER) {
        vkUsageFlags |= VK_IMAGE_USAGE_SAMPLED_BIT;
    }
    if (createinfo->usage & FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET) {
        vkUsageFlags |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    }
    if (createinfo->usage & (FSDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ |
                             FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ |
                             FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE |
                             FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE)) {
        vkUsageFlags |= VK_IMAGE_USAGE_STORAGE_BIT;
    }

    VkExternalMemoryImageCreateInfo extImageInfo;
    SDL_zero(extImageInfo);
    extImageInfo.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO;
    extImageInfo.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;

    VkImageCreateInfo imageCreateInfo;
    SDL_zero(imageCreateInfo);
    imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageCreateInfo.pNext = &extImageInfo;
    imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
    imageCreateInfo.format = SDLToVK_TextureFormat[createinfo->format];
    imageCreateInfo.extent.width = createinfo->width;
    imageCreateInfo.extent.height = createinfo->height;
    imageCreateInfo.extent.depth = 1;
    imageCreateInfo.mipLevels = 1;
    imageCreateInfo.arrayLayers = 1;
    imageCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageCreateInfo.tiling = VK_IMAGE_TILING_LINEAR;
    imageCreateInfo.usage = vkUsageFlags;
    imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VkResult vulkanResult = renderer->vkCreateImage(
        renderer->logicalDevice, &imageCreateInfo, NULL, &texture->image);
    if (vulkanResult != VK_SUCCESS) {
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        CHECK_VULKAN_ERROR_AND_RETURN(vulkanResult, vkCreateImage, NULL);
    }

    VkMemoryRequirements memReqs;
    renderer->vkGetImageMemoryRequirements(renderer->logicalDevice, texture->image, &memReqs);

    VkPhysicalDeviceMemoryProperties memProps;
    renderer->vkGetPhysicalDeviceMemoryProperties(renderer->physicalDevice, &memProps);
    Uint32 memTypeIdx = UINT32_MAX;
    for (Uint32 i = 0; i < memProps.memoryTypeCount; i++) {
        if ((memReqs.memoryTypeBits & (1u << i)) &&
            (memProps.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
            memTypeIdx = i;
            break;
        }
    }
    if (memTypeIdx == UINT32_MAX) {
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        SET_STRING_ERROR_AND_RETURN("No device-local memory type for exportable texture!", NULL);
    }

    VkMemoryDedicatedAllocateInfo dedAlloc;
    SDL_zero(dedAlloc);
    dedAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO;
    dedAlloc.image = texture->image;

    VkExportMemoryAllocateInfo exportAlloc;
    SDL_zero(exportAlloc);
    exportAlloc.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO;
    exportAlloc.pNext = &dedAlloc;
    exportAlloc.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;

    VkMemoryAllocateInfo allocInfo;
    SDL_zero(allocInfo);
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.pNext = &exportAlloc;
    allocInfo.allocationSize = memReqs.size;
    allocInfo.memoryTypeIndex = memTypeIdx;

    vulkanResult = renderer->vkAllocateMemory(
        renderer->logicalDevice, &allocInfo, NULL, &texture->dedicatedMemory);
    if (vulkanResult != VK_SUCCESS) {
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        CHECK_VULKAN_ERROR_AND_RETURN(vulkanResult, vkAllocateMemory, NULL);
    }

    vulkanResult = renderer->vkBindImageMemory(
        renderer->logicalDevice, texture->image, texture->dedicatedMemory, 0);
    if (vulkanResult != VK_SUCCESS) {
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        CHECK_VULKAN_ERROR_AND_RETURN(vulkanResult, vkBindImageMemory, NULL);
    }

    VkImageSubresource subres = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0 };
    VkSubresourceLayout subLayout;
    renderer->vkGetImageSubresourceLayout(renderer->logicalDevice, texture->image, &subres, &subLayout);
    texture->dmabufStride = (Uint32)subLayout.rowPitch;
    texture->dmabufSize = (Uint64)memReqs.size;
    texture->dmabufModifier = 0; /* DRM_FORMAT_MOD_LINEAR */

    if (createinfo->usage & FSDL_GPU_TEXTUREUSAGE_SAMPLER) {
        VkImageViewCreateInfo ivInfo;
        SDL_zero(ivInfo);
        ivInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ivInfo.image = texture->image;
        ivInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ivInfo.format = SDLToVK_TextureFormat[createinfo->format];
        ivInfo.components = texture->swizzle;
        ivInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        ivInfo.subresourceRange.levelCount = 1;
        ivInfo.subresourceRange.layerCount = 1;
        vulkanResult = renderer->vkCreateImageView(renderer->logicalDevice, &ivInfo, NULL, &texture->fullView);
        if (vulkanResult != VK_SUCCESS) {
            VULKAN_INTERNAL_DestroyTexture(renderer, texture);
            CHECK_VULKAN_ERROR_AND_RETURN(vulkanResult, vkCreateImageView, NULL);
        }
    }

    texture->subresourceCount = 1;
    texture->subresources = (VulkanTextureSubresource *)SDL_calloc(1, sizeof(VulkanTextureSubresource));
    texture->subresources[0].parent = texture;
    texture->subresources[0].layer = 0;
    texture->subresources[0].level = 0;

    if (createinfo->usage & FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET) {
        texture->subresources[0].renderTargetViews = (VkImageView *)SDL_calloc(1, sizeof(VkImageView));
        if (!VULKAN_INTERNAL_CreateSubresourceView(
                renderer, createinfo, texture, 0, 0, texture->swizzle,
                &texture->subresources[0].renderTargetViews[0])) {
            VULKAN_INTERNAL_DestroyTexture(renderer, texture);
            return NULL;
        }
    }

    VulkanCommandBuffer *barrierCommandBuffer = (VulkanCommandBuffer *)VULKAN_AcquireCommandBuffer((FSDL_GPURenderer *)renderer);
    VULKAN_INTERNAL_TextureTransitionToDefaultUsage(
        renderer, barrierCommandBuffer, VULKAN_TEXTURE_USAGE_MODE_UNINITIALIZED, texture);
    VULKAN_INTERNAL_TrackTexture(barrierCommandBuffer, texture);
    VULKAN_Submit((FSDL_GPUCommandBuffer *)barrierCommandBuffer);

    VulkanTextureContainer *container = (VulkanTextureContainer *)SDL_calloc(1, sizeof(VulkanTextureContainer));
    container->header.info = *createinfo;
    container->header.info.props = SDL_CreateProperties();
    if (createinfo->props) {
        SDL_CopyProperties(createinfo->props, container->header.info.props);
    }
    container->canBeCycled = false;
    container->activeTexture = texture;
    container->textureCapacity = 1;
    container->textureCount = 1;
    container->textures = (VulkanTexture **)SDL_malloc(sizeof(VulkanTexture *));
    container->textures[0] = texture;
    texture->container = container;
    texture->containerIndex = 0;

    return (FSDL_GPUTexture *)container;
}

static bool VULKAN_ExportTextureDmaBuf(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTexture *texture,
    int *out_fd,
    Uint32 *out_stride,
    Uint64 *out_size,
    Uint64 *out_modifier)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanTextureContainer *container = (VulkanTextureContainer *)texture;
    if (!renderer || !renderer->vkGetMemoryFdKHR || !container || !container->activeTexture) {
        return false;
    }
    VulkanTexture *vkTex = container->activeTexture;
    if (vkTex->dedicatedMemory == VK_NULL_HANDLE) {
        SDL_SetError("Texture was not created with FSDL_CreateGPUExportableTexture");
        return false;
    }

    VkMemoryGetFdInfoKHR fdInfo;
    SDL_zero(fdInfo);
    fdInfo.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR;
    fdInfo.memory = vkTex->dedicatedMemory;
    fdInfo.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;

    int fd = -1;
    VkResult res = renderer->vkGetMemoryFdKHR(renderer->logicalDevice, &fdInfo, &fd);
    if (res != VK_SUCCESS || fd < 0) {
        CHECK_VULKAN_ERROR_AND_RETURN(res, vkGetMemoryFdKHR, false);
    }

    *out_fd = fd;
    if (out_stride) *out_stride = vkTex->dmabufStride;
    if (out_size) *out_size = vkTex->dmabufSize;
    if (out_modifier) *out_modifier = vkTex->dmabufModifier;
    return true;
}

static FSDL_GPUTexture *VULKAN_ImportTextureDmaBuf(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUDmaBufImportInfo *info)
{
#ifndef SDL_PLATFORM_WIN32
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    if (!renderer || !renderer->externalSharing || !info || info->dmabuf_fd < 0 ||
        info->width == 0 || info->height == 0) {
        return NULL;
    }

    VkFormat vkFmt = SDLToVK_TextureFormat[info->format];
    if (vkFmt == VK_FORMAT_UNDEFINED) {
        SDL_SetError("Unsupported texture format for DMA-BUF import");
        return NULL;
    }

    VulkanTexture *texture = (VulkanTexture *)SDL_calloc(1, sizeof(VulkanTexture));
    if (!texture) {
        return NULL;
    }

    texture->depth = 1;
    texture->levelCount = 1;
    texture->layerCount = 1;
    texture->type = FSDL_GPU_TEXTURETYPE_2D;
    texture->aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
    texture->usage = info->usage;
    texture->swizzle.r = VK_COMPONENT_SWIZZLE_IDENTITY;
    texture->swizzle.g = VK_COMPONENT_SWIZZLE_IDENTITY;
    texture->swizzle.b = VK_COMPONENT_SWIZZLE_IDENTITY;
    texture->swizzle.a = VK_COMPONENT_SWIZZLE_IDENTITY;

    VkImageUsageFlags vkUsageFlags = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (info->usage & FSDL_GPU_TEXTUREUSAGE_SAMPLER) {
        vkUsageFlags |= VK_IMAGE_USAGE_SAMPLED_BIT;
    }
    if (info->usage & FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET) {
        vkUsageFlags |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    }
    if (info->usage & (FSDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ |
                       FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ |
                       FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE |
                       FSDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE)) {
        vkUsageFlags |= VK_IMAGE_USAGE_STORAGE_BIT;
    }

    VkExternalMemoryImageCreateInfo extImageInfo;
    SDL_zero(extImageInfo);
    extImageInfo.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO;
    extImageInfo.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;

    VkImageCreateInfo imageCreateInfo;
    SDL_zero(imageCreateInfo);
    imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageCreateInfo.pNext = &extImageInfo;
    imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
    imageCreateInfo.format = vkFmt;
    imageCreateInfo.extent.width = info->width;
    imageCreateInfo.extent.height = info->height;
    imageCreateInfo.extent.depth = 1;
    imageCreateInfo.mipLevels = 1;
    imageCreateInfo.arrayLayers = 1;
    imageCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageCreateInfo.tiling = VK_IMAGE_TILING_LINEAR;
    imageCreateInfo.usage = vkUsageFlags;
    imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

#ifdef VK_EXT_image_drm_format_modifier
    VkSubresourceLayout planeLayout;
    VkImageDrmFormatModifierExplicitCreateInfoEXT modInfo;
    if (renderer->supportsDrmFormatModifier && info->modifier != UINT64_MAX && info->stride > 0) {
        SDL_zero(planeLayout);
        planeLayout.offset = info->offset;
        planeLayout.rowPitch = info->stride;

        SDL_zero(modInfo);
        modInfo.sType = VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT;
        modInfo.drmFormatModifier = info->modifier;
        modInfo.drmFormatModifierPlaneCount = 1;
        modInfo.pPlaneLayouts = &planeLayout;

        extImageInfo.pNext = &modInfo;
        imageCreateInfo.tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT;
    }
#endif

    VkResult vulkanResult = renderer->vkCreateImage(
        renderer->logicalDevice, &imageCreateInfo, NULL, &texture->image);
    if (vulkanResult != VK_SUCCESS) {
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        CHECK_VULKAN_ERROR_AND_RETURN(vulkanResult, vkCreateImage, NULL);
    }

    VkMemoryRequirements memReqs;
    renderer->vkGetImageMemoryRequirements(renderer->logicalDevice, texture->image, &memReqs);
    Uint32 typeBits = memReqs.memoryTypeBits;

    if (renderer->vkGetMemoryFdPropertiesKHR) {
        VkMemoryFdPropertiesKHR fdProps;
        SDL_zero(fdProps);
        fdProps.sType = VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR;
        if (renderer->vkGetMemoryFdPropertiesKHR(
                renderer->logicalDevice, VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,
                info->dmabuf_fd, &fdProps) == VK_SUCCESS) {
            typeBits &= fdProps.memoryTypeBits;
        }
    }

    VkPhysicalDeviceMemoryProperties memProps;
    renderer->vkGetPhysicalDeviceMemoryProperties(renderer->physicalDevice, &memProps);
    Uint32 memTypeIdx = UINT32_MAX;
    for (Uint32 i = 0; i < memProps.memoryTypeCount; i++) {
        if ((typeBits & (1u << i)) &&
            (memProps.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) {
            memTypeIdx = i;
            break;
        }
    }
    if (memTypeIdx == UINT32_MAX) {
        for (Uint32 i = 0; i < memProps.memoryTypeCount; i++) {
            if (typeBits & (1u << i)) {
                memTypeIdx = i;
                break;
            }
        }
    }
    if (memTypeIdx == UINT32_MAX) {
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        SET_STRING_ERROR_AND_RETURN("No compatible memory type for DMA-BUF import!", NULL);
    }

    int dup_fd = dup(info->dmabuf_fd);
    if (dup_fd < 0) {
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        SDL_SetError("dup(dmabuf_fd) failed for DMA-BUF import");
        return NULL;
    }

    VkMemoryDedicatedAllocateInfo dedAlloc;
    SDL_zero(dedAlloc);
    dedAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO;
    dedAlloc.image = texture->image;

    VkImportMemoryFdInfoKHR importFdInfo;
    SDL_zero(importFdInfo);
    importFdInfo.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR;
    importFdInfo.pNext = &dedAlloc;
    importFdInfo.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
    importFdInfo.fd = dup_fd;

    VkMemoryAllocateInfo allocInfo;
    SDL_zero(allocInfo);
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.pNext = &importFdInfo;
    allocInfo.allocationSize = memReqs.size;
    allocInfo.memoryTypeIndex = memTypeIdx;

    vulkanResult = renderer->vkAllocateMemory(
        renderer->logicalDevice, &allocInfo, NULL, &texture->dedicatedMemory);
    if (vulkanResult != VK_SUCCESS) {
        close(dup_fd);
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        CHECK_VULKAN_ERROR_AND_RETURN(vulkanResult, vkAllocateMemory, NULL);
    }

    vulkanResult = renderer->vkBindImageMemory(
        renderer->logicalDevice, texture->image, texture->dedicatedMemory, 0);
    if (vulkanResult != VK_SUCCESS) {
        VULKAN_INTERNAL_DestroyTexture(renderer, texture);
        CHECK_VULKAN_ERROR_AND_RETURN(vulkanResult, vkBindImageMemory, NULL);
    }

    texture->dmabufStride = info->stride;
    texture->dmabufSize = (Uint64)memReqs.size;
    texture->dmabufModifier = info->modifier;

    if (info->usage & FSDL_GPU_TEXTUREUSAGE_SAMPLER) {
        VkImageViewCreateInfo ivInfo;
        SDL_zero(ivInfo);
        ivInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ivInfo.image = texture->image;
        ivInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ivInfo.format = vkFmt;
        ivInfo.components = texture->swizzle;
        ivInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        ivInfo.subresourceRange.levelCount = 1;
        ivInfo.subresourceRange.layerCount = 1;
        vulkanResult = renderer->vkCreateImageView(renderer->logicalDevice, &ivInfo, NULL, &texture->fullView);
        if (vulkanResult != VK_SUCCESS) {
            VULKAN_INTERNAL_DestroyTexture(renderer, texture);
            CHECK_VULKAN_ERROR_AND_RETURN(vulkanResult, vkCreateImageView, NULL);
        }
    }

    FSDL_GPUTextureCreateInfo texCi;
    SDL_zero(texCi);
    texCi.type = FSDL_GPU_TEXTURETYPE_2D;
    texCi.format = info->format;
    texCi.usage = info->usage;
    texCi.width = info->width;
    texCi.height = info->height;
    texCi.layer_count_or_depth = 1;
    texCi.num_levels = 1;
    texCi.sample_count = FSDL_GPU_SAMPLECOUNT_1;

    texture->subresourceCount = 1;
    texture->subresources = (VulkanTextureSubresource *)SDL_calloc(1, sizeof(VulkanTextureSubresource));
    texture->subresources[0].parent = texture;
    texture->subresources[0].layer = 0;
    texture->subresources[0].level = 0;

    if (info->usage & FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET) {
        texture->subresources[0].renderTargetViews = (VkImageView *)SDL_calloc(1, sizeof(VkImageView));
        if (!VULKAN_INTERNAL_CreateSubresourceView(
                renderer, &texCi, texture, 0, 0, texture->swizzle,
                &texture->subresources[0].renderTargetViews[0])) {
            VULKAN_INTERNAL_DestroyTexture(renderer, texture);
            return NULL;
        }
    }

    VulkanCommandBuffer *barrierCommandBuffer = (VulkanCommandBuffer *)VULKAN_AcquireCommandBuffer((FSDL_GPURenderer *)renderer);
    VULKAN_INTERNAL_TextureTransitionToDefaultUsage(
        renderer, barrierCommandBuffer, VULKAN_TEXTURE_USAGE_MODE_UNINITIALIZED, texture);
    VULKAN_INTERNAL_TrackTexture(barrierCommandBuffer, texture);
    VULKAN_Submit((FSDL_GPUCommandBuffer *)barrierCommandBuffer);

    VulkanTextureContainer *container = (VulkanTextureContainer *)SDL_calloc(1, sizeof(VulkanTextureContainer));
    container->header.info = texCi;
    container->header.info.props = SDL_CreateProperties();
    container->canBeCycled = false;
    container->activeTexture = texture;
    container->textureCapacity = 1;
    container->textureCount = 1;
    container->textures = (VulkanTexture **)SDL_malloc(sizeof(VulkanTexture *));
    container->textures[0] = texture;
    texture->container = container;
    texture->containerIndex = 0;

    return (FSDL_GPUTexture *)container;
#else
    (void)driverData;
    (void)info;
    return NULL;
#endif
}

static FSDL_GPUTimelineSemaphore *VULKAN_CreateTimelineSemaphore(
    FSDL_GPURenderer *driverData,
    Uint64 initial_value)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    if (!renderer || !renderer->externalSharing) {
        return NULL;
    }

    PFN_vkGetInstanceProcAddr pfnGetInstanceProcAddr =
        (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
    PFN_vkGetPhysicalDeviceExternalSemaphoreProperties pfnGetExtSemProps =
        pfnGetInstanceProcAddr
            ? (PFN_vkGetPhysicalDeviceExternalSemaphoreProperties)
              pfnGetInstanceProcAddr(renderer->instance, "vkGetPhysicalDeviceExternalSemaphoreProperties")
            : NULL;
    if (pfnGetExtSemProps) {
        VkSemaphoreTypeCreateInfo queryTypeInfo;
        SDL_zero(queryTypeInfo);
        queryTypeInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        queryTypeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;

        VkPhysicalDeviceExternalSemaphoreInfo extSemInfo;
        SDL_zero(extSemInfo);
        extSemInfo.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_SEMAPHORE_INFO;
        extSemInfo.pNext = &queryTypeInfo;
        extSemInfo.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;

        VkExternalSemaphoreProperties extSemProps;
        SDL_zero(extSemProps);
        extSemProps.sType = VK_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_PROPERTIES;
        pfnGetExtSemProps(renderer->physicalDevice, &extSemInfo, &extSemProps);

        if (!(extSemProps.externalSemaphoreFeatures & VK_EXTERNAL_SEMAPHORE_FEATURE_EXPORTABLE_BIT)) {
            SDL_SetError("OPAQUE_FD exportable timeline semaphore not supported by physical device");
            return NULL;
        }
    }

    VkExportSemaphoreCreateInfo exportInfo;
    SDL_zero(exportInfo);
    exportInfo.sType = VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO;
    exportInfo.handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;

    VkSemaphoreTypeCreateInfo typeInfo;
    SDL_zero(typeInfo);
    typeInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
    typeInfo.pNext = &exportInfo;
    typeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    typeInfo.initialValue = initial_value;

    VkSemaphoreCreateInfo semInfo;
    SDL_zero(semInfo);
    semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    semInfo.pNext = &typeInfo;

    VulkanTimelineSemaphore *sem = (VulkanTimelineSemaphore *)SDL_calloc(1, sizeof(VulkanTimelineSemaphore));
    if (!sem) return NULL;

    VkResult res = renderer->vkCreateSemaphore(renderer->logicalDevice, &semInfo, NULL, &sem->semaphore);
    if (res != VK_SUCCESS) {
        SDL_free(sem);
        CHECK_VULKAN_ERROR_AND_RETURN(res, vkCreateSemaphore, NULL);
    }
    return (FSDL_GPUTimelineSemaphore *)sem;
}

static void VULKAN_DestroyTimelineSemaphore(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanTimelineSemaphore *vkSem = (VulkanTimelineSemaphore *)sem;
    if (!renderer || !vkSem) return;
    if (vkSem->semaphore != VK_NULL_HANDLE) {
        renderer->vkDestroySemaphore(renderer->logicalDevice, vkSem->semaphore, NULL);
    }
    SDL_free(vkSem);
}

static bool VULKAN_ExportTimelineSemaphoreFD(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem,
    int *out_fd)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanTimelineSemaphore *vkSem = (VulkanTimelineSemaphore *)sem;
    if (!renderer || !renderer->vkGetSemaphoreFdKHR || !vkSem || !out_fd) {
        return false;
    }

    VkSemaphoreGetFdInfoKHR fdInfo;
    SDL_zero(fdInfo);
    fdInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR;
    fdInfo.semaphore = vkSem->semaphore;
    fdInfo.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;

    int fd = -1;
    VkResult res = renderer->vkGetSemaphoreFdKHR(renderer->logicalDevice, &fdInfo, &fd);
    if (res != VK_SUCCESS || fd < 0) {
        CHECK_VULKAN_ERROR_AND_RETURN(res, vkGetSemaphoreFdKHR, false);
    }
    *out_fd = fd;
    return true;
}

static FSDL_GPUTimelineSemaphore *VULKAN_ImportTimelineSemaphoreFD(
    FSDL_GPURenderer *driverData,
    int fd)
{
#ifndef SDL_PLATFORM_WIN32
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    if (!renderer || !renderer->externalSharing || !renderer->vkImportSemaphoreFdKHR || fd < 0) {
        return NULL;
    }

    VkSemaphoreTypeCreateInfo typeInfo;
    SDL_zero(typeInfo);
    typeInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
    typeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    typeInfo.initialValue = 0;

    VkSemaphoreCreateInfo semInfo;
    SDL_zero(semInfo);
    semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    semInfo.pNext = &typeInfo;

    VulkanTimelineSemaphore *sem = (VulkanTimelineSemaphore *)SDL_calloc(1, sizeof(VulkanTimelineSemaphore));
    if (!sem) return NULL;

    VkResult res = renderer->vkCreateSemaphore(renderer->logicalDevice, &semInfo, NULL, &sem->semaphore);
    if (res != VK_SUCCESS) {
        SDL_free(sem);
        CHECK_VULKAN_ERROR_AND_RETURN(res, vkCreateSemaphore, NULL);
    }

    int dup_fd = dup(fd);
    if (dup_fd < 0) {
        renderer->vkDestroySemaphore(renderer->logicalDevice, sem->semaphore, NULL);
        SDL_free(sem);
        SDL_SetError("dup(fd) failed for timeline semaphore import");
        return NULL;
    }

    VkImportSemaphoreFdInfoKHR importInfo;
    SDL_zero(importInfo);
    importInfo.sType = VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR;
    importInfo.semaphore = sem->semaphore;
    importInfo.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;
    importInfo.fd = dup_fd;

    res = renderer->vkImportSemaphoreFdKHR(renderer->logicalDevice, &importInfo);
    if (res != VK_SUCCESS) {
        close(dup_fd);
        renderer->vkDestroySemaphore(renderer->logicalDevice, sem->semaphore, NULL);
        SDL_free(sem);
        CHECK_VULKAN_ERROR_AND_RETURN(res, vkImportSemaphoreFdKHR, NULL);
    }

    return (FSDL_GPUTimelineSemaphore *)sem;
#else
    (void)driverData;
    (void)fd;
    return NULL;
#endif
}

static bool VULKAN_AddCommandBufferWaitSemaphore(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 value)
{
    VulkanCommandBuffer *cb = (VulkanCommandBuffer *)commandBuffer;
    VulkanTimelineSemaphore *vkSem = (VulkanTimelineSemaphore *)sem;
    if (!cb || !vkSem) return false;

    if (cb->waitSemaphoreCount == cb->waitSemaphoreCapacity) {
        cb->waitSemaphoreCapacity += 4;
        cb->waitSemaphores = SDL_realloc(cb->waitSemaphores, cb->waitSemaphoreCapacity * sizeof(VkSemaphore));
        cb->waitSemaphoreValues = SDL_realloc(cb->waitSemaphoreValues, cb->waitSemaphoreCapacity * sizeof(Uint64));
    }
    cb->waitSemaphores[cb->waitSemaphoreCount] = vkSem->semaphore;
    cb->waitSemaphoreValues[cb->waitSemaphoreCount] = value;
    cb->waitSemaphoreCount += 1;
    cb->hasTimelineSemaphores = true;
    return true;
}

static bool VULKAN_AddCommandBufferSignalSemaphore(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 value)
{
    VulkanCommandBuffer *cb = (VulkanCommandBuffer *)commandBuffer;
    VulkanTimelineSemaphore *vkSem = (VulkanTimelineSemaphore *)sem;
    if (!cb || !vkSem) return false;

    if (cb->signalSemaphoreCount == cb->signalSemaphoreCapacity) {
        cb->signalSemaphoreCapacity += 4;
        cb->signalSemaphores = SDL_realloc(cb->signalSemaphores, cb->signalSemaphoreCapacity * sizeof(VkSemaphore));
        cb->signalSemaphoreValues = SDL_realloc(cb->signalSemaphoreValues, cb->signalSemaphoreCapacity * sizeof(Uint64));
    }
    cb->signalSemaphores[cb->signalSemaphoreCount] = vkSem->semaphore;
    cb->signalSemaphoreValues[cb->signalSemaphoreCount] = value;
    cb->signalSemaphoreCount += 1;
    cb->hasTimelineSemaphores = true;
    return true;
}

static bool VULKAN_GetTimelineSemaphoreValue(
    FSDL_GPURenderer *driverData,
    FSDL_GPUTimelineSemaphore *sem,
    Uint64 *out_value)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanTimelineSemaphore *vkSem = (VulkanTimelineSemaphore *)sem;
    if (!renderer || !renderer->vkGetSemaphoreCounterValue || !vkSem || !out_value) {
        return false;
    }
    uint64_t val = 0;
    VkResult res = renderer->vkGetSemaphoreCounterValue(renderer->logicalDevice, vkSem->semaphore, &val);
    if (res != VK_SUCCESS) {
        CHECK_VULKAN_ERROR_AND_RETURN(res, vkGetSemaphoreCounterValue, false);
    }
    *out_value = (Uint64)val;
    return true;
}

typedef struct VulkanQueryPool {
    VkQueryPool pool;
    Uint32 count;
    double timestamp_period_ns;
} VulkanQueryPool;

static FSDL_GPUQueryPool *VULKAN_CreateQueryPool(
    FSDL_GPURenderer *driverData,
    const FSDL_GPUQueryPoolCreateInfo *createinfo)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    if (!renderer || !createinfo || createinfo->count == 0) {
        return NULL;
    }
    if (createinfo->type != FSDL_GPU_QUERYTYPE_TIMESTAMP) {
        SDL_SetError("Unsupported FSDL_GPUQueryType: %d", (int)createinfo->type);
        return NULL;
    }
    float period = renderer->physicalDeviceProperties.properties.limits.timestampPeriod;
    if (period <= 0.0f) {
        SDL_SetError("Vulkan device reports timestampPeriod <= 0");
        return NULL;
    }

    VkQueryPoolCreateInfo info;
    SDL_zero(info);
    info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    info.queryType = VK_QUERY_TYPE_TIMESTAMP;
    info.queryCount = createinfo->count;

    VkQueryPool vkPool = VK_NULL_HANDLE;
    VkResult res = renderer->vkCreateQueryPool(renderer->logicalDevice, &info, NULL, &vkPool);
    if (res != VK_SUCCESS) {
        CHECK_VULKAN_ERROR_AND_RETURN(res, vkCreateQueryPool, NULL);
    }

    VulkanQueryPool *qp = (VulkanQueryPool *)SDL_calloc(1, sizeof(VulkanQueryPool));
    if (!qp) {
        renderer->vkDestroyQueryPool(renderer->logicalDevice, vkPool, NULL);
        return NULL;
    }
    qp->pool = vkPool;
    qp->count = createinfo->count;
    qp->timestamp_period_ns = (double)period;
    return (FSDL_GPUQueryPool *)qp;
}

static void VULKAN_ReleaseQueryPool(
    FSDL_GPURenderer *driverData,
    FSDL_GPUQueryPool *query_pool)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanQueryPool *qp = (VulkanQueryPool *)query_pool;
    if (!renderer || !qp) {
        return;
    }
    if (qp->pool != VK_NULL_HANDLE) {
        renderer->vkDestroyQueryPool(renderer->logicalDevice, qp->pool, NULL);
    }
    SDL_free(qp);
}

static void VULKAN_ResetQueryPool(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUQueryPool *query_pool,
    Uint32 first_query,
    Uint32 query_count)
{
    VulkanCommandBuffer *cb = (VulkanCommandBuffer *)commandBuffer;
    VulkanQueryPool *qp = (VulkanQueryPool *)query_pool;
    if (!cb || !qp || first_query + query_count > qp->count) {
        return;
    }
    cb->renderer->vkCmdResetQueryPool(cb->commandBuffer, qp->pool, first_query, query_count);
}

static void VULKAN_WriteTimestamp(
    FSDL_GPUCommandBuffer *commandBuffer,
    FSDL_GPUQueryPool *query_pool,
    Uint32 query_index)
{
    VulkanCommandBuffer *cb = (VulkanCommandBuffer *)commandBuffer;
    VulkanQueryPool *qp = (VulkanQueryPool *)query_pool;
    if (!cb || !qp || query_index >= qp->count) {
        return;
    }
    cb->renderer->vkCmdWriteTimestamp(cb->commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, qp->pool, query_index);
}

static bool VULKAN_GetTimestampQueryResults(
    FSDL_GPURenderer *driverData,
    FSDL_GPUQueryPool *query_pool,
    Uint32 first_query,
    Uint32 query_count,
    Uint64 *out_timestamps_ns)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanQueryPool *qp = (VulkanQueryPool *)query_pool;
    if (!renderer || !qp || !out_timestamps_ns || first_query + query_count > qp->count) {
        return false;
    }
    VkResult res = renderer->vkGetQueryPoolResults(
        renderer->logicalDevice,
        qp->pool,
        first_query,
        query_count,
        (size_t)query_count * sizeof(Uint64),
        out_timestamps_ns,
        sizeof(Uint64),
        VK_QUERY_RESULT_64_BIT);
    if (res == VK_NOT_READY) {
        return false;
    }
    if (res != VK_SUCCESS) {
        return false;
    }
    double period = qp->timestamp_period_ns;
    for (Uint32 i = 0; i < query_count; ++i) {
        out_timestamps_ns[i] = (Uint64)((double)out_timestamps_ns[i] * period);
    }
    return true;
}

