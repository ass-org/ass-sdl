/*
 * forksdl - Unit & Headless/Software-GPU Smoke Tests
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

#include <SDL3/SDL.h>
#include <forksdl/FSDL_gpu.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures = 0;

#define CHECK(expr)                                                                                                                                            \
    do {                                                                                                                                                       \
        if (!(expr)) {                                                                                                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);                                                                                    \
            g_failures++;                                                                                                                                      \
        }                                                                                                                                                      \
    } while (0)

static void test_pure_cpu_contract(void)
{
    int num_drivers = FSDL_GetNumGPUDrivers();
    CHECK(num_drivers >= 1);
    for (int i = 0; i < num_drivers; ++i) {
        const char *drv = FSDL_GetGPUDriver(i);
        CHECK(drv != NULL && drv[0] != '\0');
    }
    CHECK(FSDL_GetGPUDriver(-1) == NULL);
    CHECK(FSDL_GetGPUDriver(num_drivers + 10) == NULL);

    CHECK(FSDL_GPUTextureFormatTexelBlockSize(FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) == 4u);
    CHECK(FSDL_GPUTextureFormatTexelBlockSize(FSDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM) == 4u);
    CHECK(FSDL_GPUTextureFormatTexelBlockSize(FSDL_GPU_TEXTUREFORMAT_R8_UNORM) == 1u);
    CHECK(FSDL_GPUTextureFormatTexelBlockSize(FSDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT) == 8u);
    CHECK(FSDL_CalculateGPUTextureFormatSize(FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 64u, 64u, 1u) == 64u * 64u * 4u);
    CHECK(FSDL_GetPixelFormatFromGPUTextureFormat(FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) == SDL_PIXELFORMAT_RGBA32);
    CHECK(FSDL_GetGPUTextureFormatFromPixelFormat(SDL_PIXELFORMAT_BGRA32) == FSDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM);

    /* Null-safety for core and forksdl extension entrypoints */
    FSDL_DestroyGPUDevice(NULL);
    FSDL_ReleaseGPUTexture(NULL, NULL);
    CHECK(FSDL_CreateGPUExportableTexture(NULL, NULL) == NULL);
    CHECK(FSDL_ImportGPUTextureDmaBuf(NULL, NULL) == NULL);
    CHECK(FSDL_ImportGPUTextureHandle(NULL, NULL) == NULL);
    CHECK(!FSDL_ExportGPUTextureDmaBuf(NULL, NULL, NULL, NULL, NULL, NULL));
    CHECK(!FSDL_ExportGPUTextureHandle(NULL, NULL, NULL, NULL, NULL, NULL));
    CHECK(FSDL_CreateGPUTimelineSemaphore(NULL, 0) == NULL);
    FSDL_DestroyGPUTimelineSemaphore(NULL, NULL);
    CHECK(!FSDL_ExportGPUTimelineSemaphoreFD(NULL, NULL, NULL));
    CHECK(!FSDL_ExportGPUTimelineSemaphoreHandle(NULL, NULL, NULL));
    CHECK(FSDL_ImportGPUTimelineSemaphoreFD(NULL, -1) == NULL);
    CHECK(FSDL_ImportGPUTimelineSemaphoreHandle(NULL, 0) == NULL);
    CHECK(!FSDL_AddGPUCommandBufferWaitSemaphore(NULL, NULL, 0));
    CHECK(!FSDL_AddGPUCommandBufferSignalSemaphore(NULL, NULL, 0));
    CHECK(!FSDL_GetGPUTimelineSemaphoreValue(NULL, NULL, NULL));
}

static void test_gpu_or_software_backend(void)
{
    bool sdl_inited = SDL_Init(SDL_INIT_VIDEO);
    if (!sdl_inited) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        sdl_inited = SDL_Init(SDL_INIT_VIDEO);
    }
    if (!sdl_inited) {
        printf("[forksdl_tests] SDL_Init(VIDEO) unavailable (%s); skipping device tests.\n", SDL_GetError());
        return;
    }

    SDL_PropertiesID props = SDL_CreateProperties();
    CHECK(props != 0);
    SDL_SetBooleanProperty(props, FSDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, FSDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
    SDL_SetBooleanProperty(props, FSDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);
    SDL_SetBooleanProperty(props, FSDL_PROP_GPU_DEVICE_CREATE_EXTERNAL_SHARING_BOOLEAN, true);

    FSDL_GPUDevice *dev = FSDL_CreateGPUDeviceWithProperties(props);
    if (!dev) {
        SDL_SetBooleanProperty(props, FSDL_PROP_GPU_DEVICE_CREATE_EXTERNAL_SHARING_BOOLEAN, false);
        dev = FSDL_CreateGPUDeviceWithProperties(props);
    }
    SDL_DestroyProperties(props);
    if (!dev) {
        printf("[forksdl_tests] No hardware or software GPU driver available (%s); skipping device tests.\n", SDL_GetError());
        SDL_Quit();
        return;
    }

    const char *drv = FSDL_GetGPUDeviceDriver(dev);
    CHECK(drv != NULL && drv[0] != '\0');
    SDL_PropertiesID dev_props = FSDL_GetGPUDeviceProperties(dev);
    const char *dev_name = dev_props ? SDL_GetStringProperty(dev_props, FSDL_PROP_GPU_DEVICE_NAME_STRING, NULL) : NULL;
    printf("[forksdl_tests] Active GPU driver: %s (device: %s)\n", drv ? drv : "(null)", dev_name ? dev_name : "(unknown)");

    /* Texture upload -> GPU copy -> download pixel-perfect roundtrip */
    const Uint32 W = 32u;
    const Uint32 H = 32u;
    const Uint32 BYTES = W * H * 4u;

    FSDL_GPUTextureCreateInfo tci;
    SDL_memset(&tci, 0, sizeof(tci));
    tci.type = FSDL_GPU_TEXTURETYPE_2D;
    tci.format = FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    tci.usage = FSDL_GPU_TEXTUREUSAGE_SAMPLER | FSDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    tci.width = W;
    tci.height = H;
    tci.layer_count_or_depth = 1u;
    tci.num_levels = 1u;
    tci.sample_count = FSDL_GPU_SAMPLECOUNT_1;

    FSDL_GPUTexture *tex = FSDL_CreateGPUTexture(dev, &tci);
    CHECK(tex != NULL);

    FSDL_GPUTransferBufferCreateInfo up_ci = {FSDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, BYTES, 0};
    FSDL_GPUTransferBufferCreateInfo dn_ci = {FSDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, BYTES, 0};
    FSDL_GPUTransferBuffer *up_buf = FSDL_CreateGPUTransferBuffer(dev, &up_ci);
    FSDL_GPUTransferBuffer *dn_buf = FSDL_CreateGPUTransferBuffer(dev, &dn_ci);
    CHECK(up_buf != NULL);
    CHECK(dn_buf != NULL);

    if (tex && up_buf && dn_buf) {
        Uint8 *mapped_up = (Uint8 *)FSDL_MapGPUTransferBuffer(dev, up_buf, false);
        CHECK(mapped_up != NULL);
        if (mapped_up) {
            for (Uint32 i = 0u; i < W * H; ++i) {
                mapped_up[i * 4u + 0u] = 0x11u;
                mapped_up[i * 4u + 1u] = 0x22u;
                mapped_up[i * 4u + 2u] = 0x33u;
                mapped_up[i * 4u + 3u] = 0xFFu;
            }
            FSDL_UnmapGPUTransferBuffer(dev, up_buf);
        }

        FSDL_GPUCommandBuffer *cmd = FSDL_AcquireGPUCommandBuffer(dev);
        CHECK(cmd != NULL);
        if (cmd) {
            FSDL_GPUCopyPass *cp = FSDL_BeginGPUCopyPass(cmd);
            CHECK(cp != NULL);
            if (cp) {
                FSDL_GPUTextureTransferInfo src_info;
                SDL_memset(&src_info, 0, sizeof(src_info));
                src_info.transfer_buffer = up_buf;
                src_info.pixels_per_row = W;
                src_info.rows_per_layer = H;

                FSDL_GPUTextureRegion dst_reg;
                SDL_memset(&dst_reg, 0, sizeof(dst_reg));
                dst_reg.texture = tex;
                dst_reg.w = W;
                dst_reg.h = H;
                dst_reg.d = 1u;

                FSDL_UploadToGPUTexture(cp, &src_info, &dst_reg, false);

                FSDL_GPUTextureTransferInfo dst_info;
                SDL_memset(&dst_info, 0, sizeof(dst_info));
                dst_info.transfer_buffer = dn_buf;
                dst_info.pixels_per_row = W;
                dst_info.rows_per_layer = H;

                FSDL_DownloadFromGPUTexture(cp, &dst_reg, &dst_info);
                FSDL_EndGPUCopyPass(cp);
            }
            CHECK(FSDL_SubmitGPUCommandBuffer(cmd));
            CHECK(FSDL_WaitForGPUIdle(dev));
        }

        const Uint8 *mapped_dn = (const Uint8 *)FSDL_MapGPUTransferBuffer(dev, dn_buf, false);
        CHECK(mapped_dn != NULL);
        if (mapped_dn) {
            CHECK(mapped_dn[0] == 0x11u && mapped_dn[1] == 0x22u && mapped_dn[2] == 0x33u && mapped_dn[3] == 0xFFu);
            Uint32 last = (W * H - 1u) * 4u;
            CHECK(mapped_dn[last + 0u] == 0x11u && mapped_dn[last + 1u] == 0x22u && mapped_dn[last + 2u] == 0x33u && mapped_dn[last + 3u] == 0xFFu);
            FSDL_UnmapGPUTransferBuffer(dev, dn_buf);
        }
    }

    if (up_buf) FSDL_ReleaseGPUTransferBuffer(dev, up_buf);
    if (dn_buf) FSDL_ReleaseGPUTransferBuffer(dev, dn_buf);
    if (tex) FSDL_ReleaseGPUTexture(dev, tex);

    /* Timeline semaphore extension roundtrip (when supported by active driver) */
    FSDL_GPUTimelineSemaphore *sem = FSDL_CreateGPUTimelineSemaphore(dev, 42ULL);
    if (sem) {
        Uint64 val = 0ULL;
        CHECK(FSDL_GetGPUTimelineSemaphoreValue(dev, sem, &val));
        CHECK(val == 42ULL);

        FSDL_GPUCommandBuffer *cmd = FSDL_AcquireGPUCommandBuffer(dev);
        CHECK(cmd != NULL);
        if (cmd) {
            CHECK(FSDL_AddGPUCommandBufferSignalSemaphore(cmd, sem, 43ULL));
            CHECK(FSDL_SubmitGPUCommandBuffer(cmd));
            CHECK(FSDL_WaitForGPUIdle(dev));
        }
        CHECK(FSDL_GetGPUTimelineSemaphoreValue(dev, sem, &val));
        CHECK(val == 43ULL);
        FSDL_DestroyGPUTimelineSemaphore(dev, sem);
    }

    /* GPU timestamp query pool roundtrip (when supported by active driver) */
    FSDL_GPUQueryPoolCreateInfo qp_info;
    SDL_zero(qp_info);
    qp_info.type = FSDL_GPU_QUERYTYPE_TIMESTAMP;
    qp_info.count = 4;
    FSDL_GPUQueryPool *qp = FSDL_CreateGPUQueryPool(dev, &qp_info);
    if (qp) {
        FSDL_GPUCommandBuffer *cmd = FSDL_AcquireGPUCommandBuffer(dev);
        CHECK(cmd != NULL);
        if (cmd) {
            FSDL_ResetGPUQueryPool(cmd, qp, 0, 4);
            FSDL_WriteGPUTimestamp(cmd, qp, 0);
            FSDL_WriteGPUTimestamp(cmd, qp, 1);
            CHECK(FSDL_SubmitGPUCommandBuffer(cmd));
            CHECK(FSDL_WaitForGPUIdle(dev));
        }
        Uint64 ts[2] = {0, 0};
        CHECK(FSDL_GetGPUTimestampQueryResults(dev, qp, 0, 2, ts));
        CHECK(ts[1] >= ts[0]);
        FSDL_ReleaseGPUQueryPool(dev, qp);
    }

    FSDL_DestroyGPUDevice(dev);
    SDL_Quit();
}

int main(int argc, char **argv)
{
    bool run_cpu = true;
    bool run_gpu = true;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--cpu") == 0) {
            run_gpu = false;
        } else if (strcmp(argv[i], "--gpu") == 0) {
            run_cpu = false;
        }
    }
    if (run_cpu) {
        test_pure_cpu_contract();
    }
    if (run_gpu) {
        test_gpu_or_software_backend();
    }

    if (g_failures > 0) {
        fprintf(stderr, "[forksdl_tests] %d assertion(s) FAILED.\n", g_failures);
        return 1;
    }
    printf("[forksdl_tests] All assertions PASSED.\n");
    return 0;
}
