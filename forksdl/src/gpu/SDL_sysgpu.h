/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
/* #include "../video/SDL_sysvideo.h" (provided by FSDL_ext.h) */
#include "SDL_internal.h"

#ifndef FSDL_GPU_DRIVER_H
#define FSDL_GPU_DRIVER_H

// GraphicsDevice Limits

#define MAX_TEXTURE_SAMPLERS_PER_STAGE 16
#define MAX_STORAGE_TEXTURES_PER_STAGE 8
#define MAX_STORAGE_BUFFERS_PER_STAGE  8
#define MAX_UNIFORM_BUFFERS_PER_STAGE  4
#define MAX_COMPUTE_WRITE_TEXTURES     8
#define MAX_COMPUTE_WRITE_BUFFERS      8
#define UNIFORM_BUFFER_SIZE            32768
#define MAX_VERTEX_BUFFERS             16
#define MAX_VERTEX_ATTRIBUTES          16
#define MAX_COLOR_TARGET_BINDINGS      8
#define MAX_PRESENT_COUNT              16
#define MAX_FRAMES_IN_FLIGHT           3

// Common Structs

typedef struct Pass
{
    FSDL_GPUCommandBuffer *command_buffer;
    bool in_progress;
} Pass;

typedef struct ComputePass
{
    FSDL_GPUCommandBuffer *command_buffer;
    bool in_progress;

    FSDL_GPUComputePipeline *compute_pipeline;

    bool sampler_bound[MAX_TEXTURE_SAMPLERS_PER_STAGE];
    bool read_only_storage_texture_bound[MAX_STORAGE_TEXTURES_PER_STAGE];
    bool read_only_storage_buffer_bound[MAX_STORAGE_BUFFERS_PER_STAGE];
    bool read_write_storage_texture_bound[MAX_COMPUTE_WRITE_TEXTURES];
    bool read_write_storage_buffer_bound[MAX_COMPUTE_WRITE_BUFFERS];
} ComputePass;

typedef struct RenderPass
{
    FSDL_GPUCommandBuffer *command_buffer;
    bool in_progress;
    FSDL_GPUTexture *color_targets[MAX_COLOR_TARGET_BINDINGS];
    Uint32 num_color_targets;
    FSDL_GPUTexture *depth_stencil_target;

    FSDL_GPUGraphicsPipeline *graphics_pipeline;

    bool vertex_sampler_bound[MAX_TEXTURE_SAMPLERS_PER_STAGE];
    bool vertex_storage_texture_bound[MAX_STORAGE_TEXTURES_PER_STAGE];
    bool vertex_storage_buffer_bound[MAX_STORAGE_BUFFERS_PER_STAGE];

    bool fragment_sampler_bound[MAX_TEXTURE_SAMPLERS_PER_STAGE];
    bool fragment_storage_texture_bound[MAX_STORAGE_TEXTURES_PER_STAGE];
    bool fragment_storage_buffer_bound[MAX_STORAGE_BUFFERS_PER_STAGE];

    // Store this for SDL_gpu.c's debug layer
    Uint32 max_viewport_width;
    Uint32 max_viewport_height;
} RenderPass;

typedef struct CommandBufferCommonHeader
{
    FSDL_GPUDevice *device;

    RenderPass render_pass;
    ComputePass compute_pass;

    Pass copy_pass;
    bool swapchain_texture_acquired;
    bool submitted;
    // used to avoid tripping assert on GenerateMipmaps
    bool ignore_render_pass_texture_validation;
} CommandBufferCommonHeader;

typedef struct TextureCommonHeader
{
    FSDL_GPUTextureCreateInfo info;
} TextureCommonHeader;

typedef struct GraphicsPipelineCommonHeader
{
    Uint32 num_vertex_samplers;
    Uint32 num_vertex_storage_textures;
    Uint32 num_vertex_storage_buffers;
    Uint32 num_vertex_uniform_buffers;

    Uint32 num_fragment_samplers;
    Uint32 num_fragment_storage_textures;
    Uint32 num_fragment_storage_buffers;
    Uint32 num_fragment_uniform_buffers;
} GraphicsPipelineCommonHeader;

typedef struct ComputePipelineCommonHeader
{
    Uint32 numSamplers;
    Uint32 numReadonlyStorageTextures;
    Uint32 numReadonlyStorageBuffers;
    Uint32 numReadWriteStorageTextures;
    Uint32 numReadWriteStorageBuffers;
    Uint32 numUniformBuffers;
} ComputePipelineCommonHeader;

typedef struct BlitFragmentUniforms
{
    // texcoord space
    float left;
    float top;
    float width;
    float height;

    Uint32 mip_level;
    float layer_or_depth;
} BlitFragmentUniforms;

typedef struct BlitPipelineCacheEntry
{
    FSDL_GPUTextureType type;
    FSDL_GPUTextureFormat format;
    FSDL_GPUGraphicsPipeline *pipeline;
} BlitPipelineCacheEntry;

// Internal Helper Utilities

#define FSDL_GPU_TEXTUREFORMAT_MAX_ENUM_VALUE        (FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_FLOAT + 1)
#define FSDL_GPU_VERTEXELEMENTFORMAT_MAX_ENUM_VALUE  (FSDL_GPU_VERTEXELEMENTFORMAT_HALF4 + 1)
#define FSDL_GPU_COMPAREOP_MAX_ENUM_VALUE            (FSDL_GPU_COMPAREOP_ALWAYS + 1)
#define FSDL_GPU_STENCILOP_MAX_ENUM_VALUE            (FSDL_GPU_STENCILOP_DECREMENT_AND_WRAP + 1)
#define FSDL_GPU_BLENDOP_MAX_ENUM_VALUE              (FSDL_GPU_BLENDOP_MAX + 1)
#define FSDL_GPU_BLENDFACTOR_MAX_ENUM_VALUE          (FSDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE + 1)
#define FSDL_GPU_SWAPCHAINCOMPOSITION_MAX_ENUM_VALUE (FSDL_GPU_SWAPCHAINCOMPOSITION_HDR10_ST2084 + 1)
#define FSDL_GPU_PRESENTMODE_MAX_ENUM_VALUE          (FSDL_GPU_PRESENTMODE_MAILBOX + 1)

static inline Sint32 Texture_GetBlockWidth(
    FSDL_GPUTextureFormat format)
{
    switch (format) {
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_FLOAT:
        return 12;
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_FLOAT:
        return 10;
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_FLOAT:
        return 8;
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_FLOAT:
        return 6;
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_FLOAT:
        return 5;
    case FSDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC4_R_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC6H_RGB_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_BC6H_RGB_UFLOAT:
    case FSDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_FLOAT:
        return 4;
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_B5G6R5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_B5G5R5A1_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_B4G4R4A4_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_A8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R32_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_INT:
    case FSDL_GPU_TEXTUREFORMAT_R32_INT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32_INT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_D16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_D24_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_D32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT:
        return 1;
    default:
        SDL_assert_release(!"Unrecognized TextureFormat!");
        return 0;
    }
}

static inline Sint32 Texture_GetBlockHeight(
    FSDL_GPUTextureFormat format)
{
    switch (format) {
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_FLOAT:
        return 12;
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_FLOAT:
        return 10;
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_FLOAT:
        return 8;
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_FLOAT:
        return 6;
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_FLOAT:
        return 5;
    case FSDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC4_R_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC6H_RGB_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_BC6H_RGB_UFLOAT:
    case FSDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_FLOAT:
        return 4;
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_B5G6R5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_B5G5R5A1_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_B4G4R4A4_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_A8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_SNORM:
    case FSDL_GPU_TEXTUREFORMAT_R16_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT:
    case FSDL_GPU_TEXTUREFORMAT_R8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R32_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_INT:
    case FSDL_GPU_TEXTUREFORMAT_R32_INT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32_INT:
    case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_D16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_D24_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_D32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT:
        return 1;
    default:
        SDL_assert_release(!"Unrecognized TextureFormat!");
        return 0;
    }
}

static inline bool IsDepthFormat(
    FSDL_GPUTextureFormat format)
{
    switch (format) {
    case FSDL_GPU_TEXTUREFORMAT_D16_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_D24_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_D32_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT:
        return true;

    default:
        return false;
    }
}

static inline bool IsStencilFormat(
    FSDL_GPUTextureFormat format)
{
    switch (format) {
    case FSDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT:
        return true;

    default:
        return false;
    }
}

static inline bool IsIntegerFormat(
    FSDL_GPUTextureFormat format)
{
    switch (format) {
    case FSDL_GPU_TEXTUREFORMAT_R8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_UINT:
    case FSDL_GPU_TEXTUREFORMAT_R8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16_INT:
    case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_INT:
        return true;

    default:
        return false;
    }
}

static inline bool IsCompressedFormat(
    FSDL_GPUTextureFormat format)
{
    switch (format) {
    case FSDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_BC4_R_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC6H_RGB_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_BC6H_RGB_UFLOAT:
    case FSDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM_SRGB:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_FLOAT:
    case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_FLOAT:
        return true;

    default:
        return false;
    }
}

static inline bool FormatHasAlpha(
    FSDL_GPUTextureFormat format)
{
    switch (format) {
        case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_12x10_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_12x12_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x5_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x6_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x8_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_10x10_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x5_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x6_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_8x8_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_6x5_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_6x6_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_5x4_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_5x5_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_ASTC_4x4_FLOAT:
            // ASTC textures may or may not have alpha; return true as this is mainly intended for validation
            return true;

        case FSDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_B5G5R5A1_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_B4G4R4A4_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_A8_UNORM:
        case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_SNORM:
        case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_SNORM:
        case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT:
        case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UINT:
        case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_UINT:
        case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_UINT:
        case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_INT:
        case FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_INT:
        case FSDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT:
        case FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB:
        case FSDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:
            return true;

        default:
            return false;
    }
}

static inline Uint32 IndexSize(FSDL_GPUIndexElementSize size)
{
    return (size == FSDL_GPU_INDEXELEMENTSIZE_16BIT) ? 2 : 4;
}

static inline Uint32 BytesPerRow(
    Sint32 width,
    FSDL_GPUTextureFormat format)
{
    Uint32 blockWidth = Texture_GetBlockWidth(format);
    Uint32 blocksPerRow = (width + blockWidth - 1) / blockWidth;
    return blocksPerRow * FSDL_GPUTextureFormatTexelBlockSize(format);
}

// Internal Macros

#define EXPAND_ARRAY_IF_NEEDED(arr, elementType, newCount, capacity, newCapacity) \
    do {                                                                          \
        if ((newCount) >= (capacity)) {                                           \
            (capacity) = (newCapacity);                                           \
            (arr) = (elementType *)SDL_realloc(                                   \
                (arr),                                                            \
                sizeof(elementType) * (capacity));                                \
        }                                                                         \
    } while (0)

// Internal Declarations

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

FSDL_GPUGraphicsPipeline *FSDL_GPU_FetchBlitPipeline(
    FSDL_GPUDevice *device,
    FSDL_GPUTextureType sourceTextureType,
    FSDL_GPUTextureFormat destinationFormat,
    FSDL_GPUShader *blitVertexShader,
    FSDL_GPUShader *blitFrom2DShader,
    FSDL_GPUShader *blitFrom2DArrayShader,
    FSDL_GPUShader *blitFrom3DShader,
    FSDL_GPUShader *blitFromCubeShader,
    FSDL_GPUShader *blitFromCubeArrayShader,
    BlitPipelineCacheEntry **blitPipelines,
    Uint32 *blitPipelineCount,
    Uint32 *blitPipelineCapacity);

void FSDL_GPU_BlitCommon(
    FSDL_GPUCommandBuffer *commandBuffer,
    const FSDL_GPUBlitInfo *info,
    FSDL_GPUSampler *blitLinearSampler,
    FSDL_GPUSampler *blitNearestSampler,
    FSDL_GPUShader *blitVertexShader,
    FSDL_GPUShader *blitFrom2DShader,
    FSDL_GPUShader *blitFrom2DArrayShader,
    FSDL_GPUShader *blitFrom3DShader,
    FSDL_GPUShader *blitFromCubeShader,
    FSDL_GPUShader *blitFromCubeArrayShader,
    BlitPipelineCacheEntry **blitPipelines,
    Uint32 *blitPipelineCount,
    Uint32 *blitPipelineCapacity);

#ifdef __cplusplus
}
#endif // __cplusplus

// FSDL_GPUDevice Definition

typedef struct FSDL_GPURenderer FSDL_GPURenderer;

struct FSDL_GPUDevice
{
    // Device

    void (*DestroyDevice)(FSDL_GPUDevice *device);

    SDL_PropertiesID (*GetDeviceProperties)(FSDL_GPUDevice *device);

    // State Creation

    FSDL_GPUComputePipeline *(*CreateComputePipeline)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUComputePipelineCreateInfo *createinfo);

    FSDL_GPUGraphicsPipeline *(*CreateGraphicsPipeline)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUGraphicsPipelineCreateInfo *createinfo);

    FSDL_GPUSampler *(*CreateSampler)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUSamplerCreateInfo *createinfo);

    FSDL_GPUShader *(*CreateShader)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUShaderCreateInfo *createinfo);

    FSDL_GPUTexture *(*CreateTexture)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUTextureCreateInfo *createinfo);

    FSDL_GPUBuffer *(*CreateBuffer)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUBufferUsageFlags usageFlags,
        Uint32 size,
        const char *debugName);

    FSDL_GPUTransferBuffer *(*CreateTransferBuffer)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTransferBufferUsage usage,
        Uint32 size,
        const char *debugName);

    // Debug Naming

    void (*SetBufferName)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUBuffer *buffer,
        const char *text);

    void (*SetTextureName)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTexture *texture,
        const char *text);

    void (*InsertDebugLabel)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const char *text);

    void (*PushDebugGroup)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const char *name);

    void (*PopDebugGroup)(
        FSDL_GPUCommandBuffer *commandBuffer);

    // Disposal

    void (*ReleaseTexture)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTexture *texture);

    void (*ReleaseSampler)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUSampler *sampler);

    void (*ReleaseBuffer)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUBuffer *buffer);

    void (*ReleaseTransferBuffer)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTransferBuffer *transferBuffer);

    void (*ReleaseShader)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUShader *shader);

    void (*ReleaseComputePipeline)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUComputePipeline *computePipeline);

    void (*ReleaseGraphicsPipeline)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUGraphicsPipeline *graphicsPipeline);

    // Render Pass

    void (*BeginRenderPass)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUColorTargetInfo *colorTargetInfos,
        Uint32 numColorTargets,
        const FSDL_GPUDepthStencilTargetInfo *depthStencilTargetInfo);

    void (*BindGraphicsPipeline)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUGraphicsPipeline *graphicsPipeline);

    void (*SetViewport)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUViewport *viewport);

    void (*SetScissor)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const SDL_Rect *scissor);

    void (*SetBlendConstants)(
        FSDL_GPUCommandBuffer *commandBuffer,
        SDL_FColor blendConstants);

    void (*SetStencilReference)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint8 reference);

    void (*BindVertexBuffers)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        const FSDL_GPUBufferBinding *bindings,
        Uint32 numBindings);

    void (*BindIndexBuffer)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUBufferBinding *binding,
        FSDL_GPUIndexElementSize indexElementSize);

    void (*BindVertexSamplers)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        const FSDL_GPUTextureSamplerBinding *textureSamplerBindings,
        Uint32 numBindings);

    void (*BindVertexStorageTextures)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        FSDL_GPUTexture *const *storageTextures,
        Uint32 numBindings);

    void (*BindVertexStorageBuffers)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        FSDL_GPUBuffer *const *storageBuffers,
        Uint32 numBindings);

    void (*BindFragmentSamplers)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        const FSDL_GPUTextureSamplerBinding *textureSamplerBindings,
        Uint32 numBindings);

    void (*BindFragmentStorageTextures)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        FSDL_GPUTexture *const *storageTextures,
        Uint32 numBindings);

    void (*BindFragmentStorageBuffers)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        FSDL_GPUBuffer *const *storageBuffers,
        Uint32 numBindings);

    void (*PushVertexUniformData)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 slotIndex,
        const void *data,
        Uint32 length);

    void (*PushFragmentUniformData)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 slotIndex,
        const void *data,
        Uint32 length);

    void (*DrawIndexedPrimitives)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 numIndices,
        Uint32 numInstances,
        Uint32 firstIndex,
        Sint32 vertexOffset,
        Uint32 firstInstance);

    void (*DrawPrimitives)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 numVertices,
        Uint32 numInstances,
        Uint32 firstVertex,
        Uint32 firstInstance);

    void (*DrawPrimitivesIndirect)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUBuffer *buffer,
        Uint32 offset,
        Uint32 drawCount);

    void (*DrawIndexedPrimitivesIndirect)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUBuffer *buffer,
        Uint32 offset,
        Uint32 drawCount);

    void (*EndRenderPass)(
        FSDL_GPUCommandBuffer *commandBuffer);

    // Compute Pass

    void (*BeginComputePass)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUStorageTextureReadWriteBinding *storageTextureBindings,
        Uint32 numStorageTextureBindings,
        const FSDL_GPUStorageBufferReadWriteBinding *storageBufferBindings,
        Uint32 numStorageBufferBindings);

    void (*BindComputePipeline)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUComputePipeline *computePipeline);

    void (*BindComputeSamplers)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        const FSDL_GPUTextureSamplerBinding *textureSamplerBindings,
        Uint32 numBindings);

    void (*BindComputeStorageTextures)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        FSDL_GPUTexture *const *storageTextures,
        Uint32 numBindings);

    void (*BindComputeStorageBuffers)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 firstSlot,
        FSDL_GPUBuffer *const *storageBuffers,
        Uint32 numBindings);

    void (*PushComputeUniformData)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 slotIndex,
        const void *data,
        Uint32 length);

    void (*DispatchCompute)(
        FSDL_GPUCommandBuffer *commandBuffer,
        Uint32 groupcountX,
        Uint32 groupcountY,
        Uint32 groupcountZ);

    void (*DispatchComputeIndirect)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUBuffer *buffer,
        Uint32 offset);

    void (*EndComputePass)(
        FSDL_GPUCommandBuffer *commandBuffer);

    // TransferBuffer Data

    void *(*MapTransferBuffer)(
        FSDL_GPURenderer *device,
        FSDL_GPUTransferBuffer *transferBuffer,
        bool cycle);

    void (*UnmapTransferBuffer)(
        FSDL_GPURenderer *device,
        FSDL_GPUTransferBuffer *transferBuffer);

    // Copy Pass

    void (*BeginCopyPass)(
        FSDL_GPUCommandBuffer *commandBuffer);

    void (*UploadToTexture)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUTextureTransferInfo *source,
        const FSDL_GPUTextureRegion *destination,
        bool cycle);

    void (*UploadToBuffer)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUTransferBufferLocation *source,
        const FSDL_GPUBufferRegion *destination,
        bool cycle);

    void (*CopyTextureToTexture)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUTextureLocation *source,
        const FSDL_GPUTextureLocation *destination,
        Uint32 w,
        Uint32 h,
        Uint32 d,
        bool cycle);

    void (*CopyBufferToBuffer)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUBufferLocation *source,
        const FSDL_GPUBufferLocation *destination,
        Uint32 size,
        bool cycle);

    void (*GenerateMipmaps)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUTexture *texture);

    void (*DownloadFromTexture)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUTextureRegion *source,
        const FSDL_GPUTextureTransferInfo *destination);

    void (*DownloadFromBuffer)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUBufferRegion *source,
        const FSDL_GPUTransferBufferLocation *destination);

    void (*EndCopyPass)(
        FSDL_GPUCommandBuffer *commandBuffer);

    void (*Blit)(
        FSDL_GPUCommandBuffer *commandBuffer,
        const FSDL_GPUBlitInfo *info);

    // Submission/Presentation

    bool (*SupportsSwapchainComposition)(
        FSDL_GPURenderer *driverData,
        SDL_Window *window,
        FSDL_GPUSwapchainComposition swapchainComposition);

    bool (*SupportsPresentMode)(
        FSDL_GPURenderer *driverData,
        SDL_Window *window,
        FSDL_GPUPresentMode presentMode);

    bool (*ClaimWindow)(
        FSDL_GPURenderer *driverData,
        SDL_Window *window);

    void (*ReleaseWindow)(
        FSDL_GPURenderer *driverData,
        SDL_Window *window);

    bool (*SetSwapchainParameters)(
        FSDL_GPURenderer *driverData,
        SDL_Window *window,
        FSDL_GPUSwapchainComposition swapchainComposition,
        FSDL_GPUPresentMode presentMode);

    bool (*SetAllowedFramesInFlight)(
        FSDL_GPURenderer *driverData,
        Uint32 allowedFramesInFlight);

    FSDL_GPUTextureFormat (*GetSwapchainTextureFormat)(
        FSDL_GPURenderer *driverData,
        SDL_Window *window);

    FSDL_GPUCommandBuffer *(*AcquireCommandBuffer)(
        FSDL_GPURenderer *driverData);

    bool (*AcquireSwapchainTexture)(
        FSDL_GPUCommandBuffer *commandBuffer,
        SDL_Window *window,
        FSDL_GPUTexture **swapchainTexture,
        Uint32 *swapchainTextureWidth,
        Uint32 *swapchainTextureHeight);

    bool (*WaitForSwapchain)(
        FSDL_GPURenderer *driverData,
        SDL_Window *window);

    bool (*WaitAndAcquireSwapchainTexture)(
        FSDL_GPUCommandBuffer *commandBuffer,
        SDL_Window *window,
        FSDL_GPUTexture **swapchainTexture,
        Uint32 *swapchainTextureWidth,
        Uint32 *swapchainTextureHeight);

    bool (*Submit)(
        FSDL_GPUCommandBuffer *commandBuffer);

    FSDL_GPUFence *(*SubmitAndAcquireFence)(
        FSDL_GPUCommandBuffer *commandBuffer);

    bool (*Cancel)(
        FSDL_GPUCommandBuffer *commandBuffer);

    bool (*Wait)(
        FSDL_GPURenderer *driverData);

    bool (*WaitForFences)(
        FSDL_GPURenderer *driverData,
        bool waitAll,
        FSDL_GPUFence *const *fences,
        Uint32 numFences);

    bool (*QueryFence)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUFence *fence);

    void (*ReleaseFence)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUFence *fence);

    // Feature Queries

    bool (*SupportsTextureFormat)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTextureFormat format,
        FSDL_GPUTextureType type,
        FSDL_GPUTextureUsageFlags usage);

    bool (*SupportsSampleCount)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTextureFormat format,
        FSDL_GPUSampleCount desiredSampleCount);

    // Optional external sharing / timeline semaphore hooks (forksdl extension, NULL if unsupported)
    FSDL_GPUTexture *(*CreateExportableTexture)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUTextureCreateInfo *createinfo);
    FSDL_GPUTexture *(*ImportTextureDmaBuf)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUDmaBufImportInfo *info);
    FSDL_GPUTexture *(*ImportTextureHandle)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUExternalHandleImportInfo *info);
    bool (*ExportTextureDmaBuf)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTexture *texture,
        int *out_fd,
        Uint32 *out_stride,
        Uint64 *out_size,
        Uint64 *out_modifier);
    bool (*ExportTextureHandle)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTexture *texture,
        Uint64 *out_handle,
        Uint32 *out_stride,
        Uint64 *out_size,
        Uint64 *out_modifier);
    FSDL_GPUTimelineSemaphore *(*CreateTimelineSemaphore)(
        FSDL_GPURenderer *driverData,
        Uint64 initial_value);
    FSDL_GPUTimelineSemaphore *(*ImportTimelineSemaphoreFD)(
        FSDL_GPURenderer *driverData,
        int fd);
    FSDL_GPUTimelineSemaphore *(*ImportTimelineSemaphoreHandle)(
        FSDL_GPURenderer *driverData,
        Uint64 handle);
    void (*DestroyTimelineSemaphore)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTimelineSemaphore *sem);
    bool (*ExportTimelineSemaphoreFD)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTimelineSemaphore *sem,
        int *out_fd);
    bool (*ExportTimelineSemaphoreHandle)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTimelineSemaphore *sem,
        Uint64 *out_handle);
    bool (*AddCommandBufferWaitSemaphore)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUTimelineSemaphore *sem,
        Uint64 value);
    bool (*AddCommandBufferSignalSemaphore)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUTimelineSemaphore *sem,
        Uint64 value);
    bool (*GetTimelineSemaphoreValue)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUTimelineSemaphore *sem,
        Uint64 *out_value);

    // forksdl: GPU Timestamp Queries (aligned with SDL #11696)
    FSDL_GPUQueryPool *(*CreateQueryPool)(
        FSDL_GPURenderer *driverData,
        const FSDL_GPUQueryPoolCreateInfo *createinfo);
    void (*ReleaseQueryPool)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUQueryPool *query_pool);
    void (*ResetQueryPool)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUQueryPool *query_pool,
        Uint32 first_query,
        Uint32 query_count);
    void (*WriteTimestamp)(
        FSDL_GPUCommandBuffer *commandBuffer,
        FSDL_GPUQueryPool *query_pool,
        Uint32 query_index);
    bool (*GetTimestampQueryResults)(
        FSDL_GPURenderer *driverData,
        FSDL_GPUQueryPool *query_pool,
        Uint32 first_query,
        Uint32 query_count,
        Uint64 *out_timestamps_ns);

    // Opaque pointer for the Driver
    FSDL_GPURenderer *driverData;

    // Store this for FSDL_GetGPUDeviceDriver()
    const char *backend;

    // Store this for FSDL_GetGPUShaderFormats()
    FSDL_GPUShaderFormat shader_formats;

    // Store this for SDL_gpu.c's debug layer
    bool debug_mode;
    bool default_enable_depth_clip;
    bool validate_feature_depth_clamp_disabled;
    bool validate_feature_anisotropy_disabled;
};

#define ASSIGN_DRIVER_FUNC(func, name) \
    result->func = name##_##func;
#define ASSIGN_DRIVER(name)                                 \
    ASSIGN_DRIVER_FUNC(DestroyDevice, name)                 \
    ASSIGN_DRIVER_FUNC(GetDeviceProperties, name)      \
    ASSIGN_DRIVER_FUNC(CreateComputePipeline, name)         \
    ASSIGN_DRIVER_FUNC(CreateGraphicsPipeline, name)        \
    ASSIGN_DRIVER_FUNC(CreateSampler, name)                 \
    ASSIGN_DRIVER_FUNC(CreateShader, name)                  \
    ASSIGN_DRIVER_FUNC(CreateTexture, name)                 \
    ASSIGN_DRIVER_FUNC(CreateBuffer, name)                  \
    ASSIGN_DRIVER_FUNC(CreateTransferBuffer, name)          \
    ASSIGN_DRIVER_FUNC(SetBufferName, name)                 \
    ASSIGN_DRIVER_FUNC(SetTextureName, name)                \
    ASSIGN_DRIVER_FUNC(InsertDebugLabel, name)              \
    ASSIGN_DRIVER_FUNC(PushDebugGroup, name)                \
    ASSIGN_DRIVER_FUNC(PopDebugGroup, name)                 \
    ASSIGN_DRIVER_FUNC(ReleaseTexture, name)                \
    ASSIGN_DRIVER_FUNC(ReleaseSampler, name)                \
    ASSIGN_DRIVER_FUNC(ReleaseBuffer, name)                 \
    ASSIGN_DRIVER_FUNC(ReleaseTransferBuffer, name)         \
    ASSIGN_DRIVER_FUNC(ReleaseShader, name)                 \
    ASSIGN_DRIVER_FUNC(ReleaseComputePipeline, name)        \
    ASSIGN_DRIVER_FUNC(ReleaseGraphicsPipeline, name)       \
    ASSIGN_DRIVER_FUNC(BeginRenderPass, name)               \
    ASSIGN_DRIVER_FUNC(BindGraphicsPipeline, name)          \
    ASSIGN_DRIVER_FUNC(SetViewport, name)                   \
    ASSIGN_DRIVER_FUNC(SetScissor, name)                    \
    ASSIGN_DRIVER_FUNC(SetBlendConstants, name)             \
    ASSIGN_DRIVER_FUNC(SetStencilReference, name)           \
    ASSIGN_DRIVER_FUNC(BindVertexBuffers, name)             \
    ASSIGN_DRIVER_FUNC(BindIndexBuffer, name)               \
    ASSIGN_DRIVER_FUNC(BindVertexSamplers, name)            \
    ASSIGN_DRIVER_FUNC(BindVertexStorageTextures, name)     \
    ASSIGN_DRIVER_FUNC(BindVertexStorageBuffers, name)      \
    ASSIGN_DRIVER_FUNC(BindFragmentSamplers, name)          \
    ASSIGN_DRIVER_FUNC(BindFragmentStorageTextures, name)   \
    ASSIGN_DRIVER_FUNC(BindFragmentStorageBuffers, name)    \
    ASSIGN_DRIVER_FUNC(PushVertexUniformData, name)         \
    ASSIGN_DRIVER_FUNC(PushFragmentUniformData, name)       \
    ASSIGN_DRIVER_FUNC(DrawIndexedPrimitives, name)         \
    ASSIGN_DRIVER_FUNC(DrawPrimitives, name)                \
    ASSIGN_DRIVER_FUNC(DrawPrimitivesIndirect, name)        \
    ASSIGN_DRIVER_FUNC(DrawIndexedPrimitivesIndirect, name) \
    ASSIGN_DRIVER_FUNC(EndRenderPass, name)                 \
    ASSIGN_DRIVER_FUNC(BeginComputePass, name)              \
    ASSIGN_DRIVER_FUNC(BindComputePipeline, name)           \
    ASSIGN_DRIVER_FUNC(BindComputeSamplers, name)           \
    ASSIGN_DRIVER_FUNC(BindComputeStorageTextures, name)    \
    ASSIGN_DRIVER_FUNC(BindComputeStorageBuffers, name)     \
    ASSIGN_DRIVER_FUNC(PushComputeUniformData, name)        \
    ASSIGN_DRIVER_FUNC(DispatchCompute, name)               \
    ASSIGN_DRIVER_FUNC(DispatchComputeIndirect, name)       \
    ASSIGN_DRIVER_FUNC(EndComputePass, name)                \
    ASSIGN_DRIVER_FUNC(MapTransferBuffer, name)             \
    ASSIGN_DRIVER_FUNC(UnmapTransferBuffer, name)           \
    ASSIGN_DRIVER_FUNC(BeginCopyPass, name)                 \
    ASSIGN_DRIVER_FUNC(UploadToTexture, name)               \
    ASSIGN_DRIVER_FUNC(UploadToBuffer, name)                \
    ASSIGN_DRIVER_FUNC(DownloadFromTexture, name)           \
    ASSIGN_DRIVER_FUNC(DownloadFromBuffer, name)            \
    ASSIGN_DRIVER_FUNC(CopyTextureToTexture, name)          \
    ASSIGN_DRIVER_FUNC(CopyBufferToBuffer, name)            \
    ASSIGN_DRIVER_FUNC(GenerateMipmaps, name)               \
    ASSIGN_DRIVER_FUNC(EndCopyPass, name)                   \
    ASSIGN_DRIVER_FUNC(Blit, name)                          \
    ASSIGN_DRIVER_FUNC(SupportsSwapchainComposition, name)  \
    ASSIGN_DRIVER_FUNC(SupportsPresentMode, name)           \
    ASSIGN_DRIVER_FUNC(ClaimWindow, name)                   \
    ASSIGN_DRIVER_FUNC(ReleaseWindow, name)                 \
    ASSIGN_DRIVER_FUNC(SetSwapchainParameters, name)        \
    ASSIGN_DRIVER_FUNC(SetAllowedFramesInFlight, name)      \
    ASSIGN_DRIVER_FUNC(GetSwapchainTextureFormat, name)     \
    ASSIGN_DRIVER_FUNC(AcquireCommandBuffer, name)          \
    ASSIGN_DRIVER_FUNC(AcquireSwapchainTexture, name)       \
    ASSIGN_DRIVER_FUNC(WaitForSwapchain, name)              \
    ASSIGN_DRIVER_FUNC(WaitAndAcquireSwapchainTexture, name)\
    ASSIGN_DRIVER_FUNC(Submit, name)                        \
    ASSIGN_DRIVER_FUNC(SubmitAndAcquireFence, name)         \
    ASSIGN_DRIVER_FUNC(Cancel, name)                        \
    ASSIGN_DRIVER_FUNC(Wait, name)                          \
    ASSIGN_DRIVER_FUNC(WaitForFences, name)                 \
    ASSIGN_DRIVER_FUNC(QueryFence, name)                    \
    ASSIGN_DRIVER_FUNC(ReleaseFence, name)                  \
    ASSIGN_DRIVER_FUNC(SupportsTextureFormat, name)         \
    ASSIGN_DRIVER_FUNC(SupportsSampleCount, name)

typedef struct FSDL_GPUBootstrap
{
    const char *name;
    bool (*PrepareDriver)(SDL_VideoDevice *_this, SDL_PropertiesID props);
    FSDL_GPUDevice *(*CreateDevice)(bool debug_mode, bool prefer_low_power, SDL_PropertiesID props);
} FSDL_GPUBootstrap;

#ifdef __cplusplus
extern "C" {
#endif

extern FSDL_GPUBootstrap VulkanDriver;
extern FSDL_GPUBootstrap D3D12Driver;
extern FSDL_GPUBootstrap MetalDriver;
extern FSDL_GPUBootstrap PrivateGPUDriver;

#ifdef __cplusplus
}
#endif

#endif // FSDL_GPU_DRIVER_H
