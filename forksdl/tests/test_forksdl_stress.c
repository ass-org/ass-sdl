#include <SDL3/SDL.h>
#include <forksdl/FSDL_gpu.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    bool use_gpu = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--gpu") == 0) {
            use_gpu = true;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 0; /* Headless environment: skip gracefully */
    }

    if (use_gpu) {
        FSDL_GPUDevice *dev = FSDL_CreateGPUDevice(
            FSDL_GPU_SHADERFORMAT_SPIRV | FSDL_GPU_SHADERFORMAT_DXIL | FSDL_GPU_SHADERFORMAT_MSL,
            false,
            NULL);
        if (dev) {
            for (int i = 0; i < 200; ++i) {
                FSDL_GPUTextureCreateInfo tinfo;
                SDL_zero(tinfo);
                tinfo.type = FSDL_GPU_TEXTURETYPE_2D;
                tinfo.format = FSDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
                tinfo.usage = FSDL_GPU_TEXTUREUSAGE_SAMPLER;
                tinfo.width = 64u + (Uint32)((i % 4) * 64u);
                tinfo.height = 64u + (Uint32)((i % 4) * 64u);
                tinfo.layer_count_or_depth = 1;
                tinfo.num_levels = 1;
                FSDL_GPUTexture *tex = FSDL_CreateGPUTexture(dev, &tinfo);
                if (tex) {
                    FSDL_ReleaseGPUTexture(dev, tex);
                }

                FSDL_GPUBufferCreateInfo binfo;
                SDL_zero(binfo);
                binfo.usage = FSDL_GPU_BUFFERUSAGE_VERTEX;
                binfo.size = 1024u + (Uint32)((i % 8) * 512u);
                FSDL_GPUBuffer *buf = FSDL_CreateGPUBuffer(dev, &binfo);
                if (buf) {
                    FSDL_ReleaseGPUBuffer(dev, buf);
                }
            }
            FSDL_DestroyGPUDevice(dev);
        }
    } else {
        /* CPU-only stress: rapid property/memory churn via SDL */
        for (int i = 0; i < 2000; ++i) {
            void *p = SDL_malloc((size_t)(64 + (i % 256)));
            if (!p) {
                SDL_Quit();
                return 1;
            }
            SDL_memset(p, i & 0xFF, (size_t)(64 + (i % 256)));
            SDL_free(p);
        }
    }

    SDL_Quit();
    return 0;
}
