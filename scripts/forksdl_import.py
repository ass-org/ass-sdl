#!/usr/bin/env python3
# This file is part of ASS.
#
# ASS is free software: you can redistribute it and/or modify it under the terms of the Affero GNU
# General Public License as published by the Free Software Foundation, either version 3 of the
# License, or (at your option) any later version.
#
# ASS is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even
# the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the Affero GNU
# General Public License for more details.
#
# You should have received a copy of the Affero GNU General Public License along with ASS.
# If not, see <https://www.gnu.org/licenses/>
#
# Copyright 2026 ludolpif <ludolpif@ass-project.org> and ASS contributors.

"""Import the SDL_GPU sources from an upstream SDL3 tree into third_party/forksdl,
renaming every GPU symbol from the SDL_ prefix to the FSDL_ prefix.

Why rename: the fork is linked in the same process as the system libSDL3 (which also
exports SDL_GPU), may be based on a newer SDL version than the system one (e.g. SDL 3.4+
GPU on a Debian 13 SDL 3.2 system), and will expose a C ABI to dynamically loaded plugins.
Distinct names guarantee no symbol clash and no accidental call into the system SDL_GPU.

All fork-specific glue lives in dedicated files (src/SDL_internal.h, src/FSDL_ext.h,
src/FSDL_ext.c) so that the imported upstream files require ZERO manual patches after
running this script.

Usage: ./scripts/forksdl_import.py <path-to-sdl3-source-tree> [dest-forksdl-dir]
"""
import pathlib
import re
import shutil
import sys

PREFIX = "FSDL_"

DEFAULT_DEST = pathlib.Path(__file__).resolve().parent.parent / "forksdl"

# (upstream path, destination path relative to third_party/forksdl)
FILES = [
    ("include/SDL3/SDL_gpu.h",                    "include/forksdl/FSDL_gpu.h"),
    ("src/gpu/SDL_gpu.c",                         "src/gpu/SDL_gpu.c"),
    ("src/gpu/SDL_sysgpu.h",                      "src/gpu/SDL_sysgpu.h"),
    ("src/gpu/vulkan/SDL_gpu_vulkan.c",           "src/gpu/vulkan/SDL_gpu_vulkan.c"),
    ("src/gpu/vulkan/SDL_gpu_vulkan_vkfuncs.h",   "src/gpu/vulkan/SDL_gpu_vulkan_vkfuncs.h"),
    ("src/gpu/d3d12/SDL_gpu_d3d12.c",             "src/gpu/d3d12/SDL_gpu_d3d12.c"),
    ("src/gpu/d3d12/D3D_Blit.hlsl",               "src/gpu/d3d12/D3D_Blit.hlsl"),
    ("src/gpu/d3d12/compile_shaders.bat",         "src/gpu/d3d12/compile_shaders.bat"),
    ("src/gpu/metal/SDL_gpu_metal.m",             "src/gpu/metal/SDL_gpu_metal.m"),
    ("src/gpu/metal/Metal_Blit.metal",            "src/gpu/metal/Metal_Blit.metal"),
    ("src/gpu/metal/compile_shaders.sh",          "src/gpu/metal/compile_shaders.sh"),
    ("src/SDL_hashtable.c",                       "src/SDL_hashtable.c"),
    ("src/SDL_hashtable.h",                       "src/SDL_hashtable.h"),
    ("LICENSE.txt",                               "LICENSE.txt"),
]

# Any SDL identifier containing "GPU" belongs to SDL_GPU, except these (core SDL / SDL_render).
GPU_TOKEN = re.compile(r"\bSDL_(\w*GPU\w*)\b")
KEEP = {
    "SDL_LOG_CATEGORY_GPU",
    "SDL_HINT_RENDER_GPU_DEBUG", "SDL_RENDER_GPU_DEBUG",
    "SDL_HINT_RENDER_GPU_LOW_POWER", "SDL_RENDER_GPU_LOW_POWER",
    "SDL_PROP_RENDERER_GPU_DEVICE_POINTER",
}

# SDL_HashTable is private in SDL 3.2 (not exported by libSDL3) and became public with a
# different signature in SDL 3.4: our copy is always renamed to FSDL_* so it never collides
# with the system libSDL3 and always matches the imported SDL_gpu_vulkan.c.
HASH_TOKEN = re.compile(r"\bSDL_(\w*Hash\w*|KeyMatch\w*|hashtable_h_)\b")

# Mechanical substitutions so imported files build out-of-tree without manual edits.
EXTRA = [
    ("<SDL3/SDL_gpu.h>", "<forksdl/FSDL_gpu.h>"),
    ("SDL_gpu_h_", "FSDL_gpu_h_"),
    ('#include "../video/SDL_sysvideo.h"', '/* #include "../video/SDL_sysvideo.h" (provided by FSDL_ext.h) */'),
    ('#include "../../events/SDL_windowevents_c.h"', '/* #include "../../events/SDL_windowevents_c.h" (provided by FSDL_ext.h) */'),
    ('#include "../../core/windows/SDL_windows.h"', '/* #include "../../core/windows/SDL_windows.h" (provided by FSDL_ext.h) */'),
    (
        '#include "../../video/directx/SDL_d3d12.h"',
        "#ifndef COBJMACROS\n#define COBJMACROS\n#endif",
        "#ifndef WIN32_LEAN_AND_MEAN\n#define WIN32_LEAN_AND_MEAN\n#endif",
        "#include <windows.h>",
        "#include <d3d12.h>",
        "#include <dxgi1_6.h>",
        "#include <dxgidebug.h>",
    ),
    ('#include "../../video/khronos/vulkan/vulkan.h"', "#include <vulkan/vulkan.h>"),
    ("SDL_GetVideoDevice()", "FSDL_GetVideoDevice()"),
]

WINDOW_FLAGS_RE = re.compile(r"\b((?:\w+->)*window)->flags\b")


def rename(text: str) -> str:
    text = GPU_TOKEN.sub(lambda m: m.group(0) if m.group(0) in KEEP else PREFIX + m.group(1), text)
    text = HASH_TOKEN.sub(lambda m: PREFIX + m.group(1), text)
    text = WINDOW_FLAGS_RE.sub(r"SDL_GetWindowFlags(\1)", text)
    for a, b in EXTRA:
        text = text.replace(a, b)
    return text


def inject_gpu_header_defs(text: str) -> str:
    anchor = "#endif /* FSDL_gpu_h_ */"
    addition = "#include <forksdl/FSDL_gpu_ext.h>\n\n" + anchor
    return text.replace(anchor, addition, 1)


def ensure_hashtable_decls(sdl_src: pathlib.Path, hashtable_h: pathlib.Path) -> None:
    """In SDL 3.4+, the public SDL_HashTable declarations moved from src/SDL_hashtable.h to
    include/SDL3/SDL_stdinc.h. If the imported src/SDL_hashtable.h lacks FSDL_CreateHashTable,
    extract the declarations from include/SDL3/SDL_stdinc.h and inject them."""
    content = hashtable_h.read_text(encoding="utf-8")
    if "FSDL_CreateHashTable" in content:
        return
    stdinc = (sdl_src / "include" / "SDL3" / "SDL_stdinc.h").read_text(encoding="utf-8")
    m = re.search(
        r"(typedef struct SDL_HashTable SDL_HashTable;.*?SDL_HashTableEmpty\(SDL_HashTable \*table\);)",
        stdinc,
        re.DOTALL,
    )
    if not m:
        raise RuntimeError("Could not locate SDL_HashTable declarations in SDL_hashtable.h or SDL_stdinc.h")
    decls = rename(m.group(1)).replace("SDL_DECLSPEC ", "")
    anchor = "#include <SDL3/SDL_begin_code.h>\n"
    content = content.replace(anchor, anchor + "\n/* Extracted from SDL_stdinc.h (SDL 3.4+) */\n" + decls + "\n", 1)
    hashtable_h.write_text(content, encoding="utf-8", newline="")


def main() -> int:
    if len(sys.argv) not in (2, 3):
        print(__doc__)
        return 2
    src = pathlib.Path(sys.argv[1]).resolve()
    dest = pathlib.Path(sys.argv[2]).resolve() if len(sys.argv) == 3 else DEFAULT_DEST
    for rel_src, rel_dst in FILES:
        s, d = src / rel_src, dest / rel_dst
        d.parent.mkdir(parents=True, exist_ok=True)
        if d.suffix in (".c", ".h", ".m", ".hlsl", ".metal"):
            out = rename(s.read_text(encoding="utf-8"))
            if rel_dst == "include/forksdl/FSDL_gpu.h":
                out = inject_gpu_header_defs(out)
            d.write_text(out, encoding="utf-8", newline="")
        else:
            shutil.copyfile(s, d)
        print(f"{rel_src} -> {dest.name}/{rel_dst}")
    ensure_hashtable_decls(src, dest / "src" / "SDL_hashtable.h")
    (dest / "UPSTREAM").write_text(f"{src.name}\n", encoding="utf-8")
    print(
        "\nNOTE: Re-apply forksdl extension hooks (external memory, timeline semaphores, GPU timestamp queries) in:\n"
        "  - src/gpu/SDL_sysgpu.h (vtable entries)\n"
        "  - src/gpu/SDL_gpu.c (FSDL_* dispatch wrappers)\n"
        "  - src/gpu/vulkan/SDL_gpu_vulkan.c (#include \"FSDL_gpu_vulkan_ext.c\" + vtable hooks)\n"
        "  - src/gpu/vulkan/SDL_gpu_vulkan_vkfuncs.h (vk*QueryPool / vkCmdWriteTimestamp / vkGetQueryPoolResults)\n"
        "  - src/gpu/d3d12/SDL_gpu_d3d12.c (#include \"FSDL_gpu_d3d12_ext.c\" + vtable hooks)\n"
        "  - src/gpu/metal/SDL_gpu_metal.m (#include \"FSDL_gpu_metal_ext.m\" + vtable hooks)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
