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

# ASS SDL - manage.py per-project hooks (upstream SDL3 + forksdl via CMake)
import logging
import os
import shutil
import subprocess
import tarfile
import tempfile
import tomllib
import zipfile
from pathlib import Path

from manage_lib.builders.build_helpers import find_cmake, get_project_install_dir, require_tools
from manage_lib.core.utils import download_file, extract_archive, run_cmd

logger = logging.getLogger(__name__)


def _stage_dir(context, proj_dir: Path) -> Path:
    plat = context.host.sys_platform
    if plat in ("linux", "steamrt"):
        return proj_dir / "build-lin" / "stage"
    if plat == "darwin":
        return proj_dir / "build-mac" / "stage"
    if plat == "win32":
        return proj_dir / "build-win" / "stage"
    raise RuntimeError(f"Unsupported platform for ass-sdl: {plat}")


def _uses_system_sdl(context) -> bool:
    return context.options.dist == "distro" or context.host.sys_platform == "steamrt"


def _make_pc_relocatable(stage: Path) -> None:
    for pc_file in stage.rglob("*.pc"):
        rel_depth = len(pc_file.parent.relative_to(stage).parts)
        rel_prefix = "${pcfiledir}" + ("/.." * rel_depth)
        lines = pc_file.read_text(encoding="utf-8").splitlines()
        new_lines = [f"prefix={rel_prefix}" if l.startswith("prefix=") else l for l in lines]
        pc_file.write_text("\n".join(new_lines) + "\n", encoding="utf-8")


def _build_forksdl(context, proj_dir: Path, stage: Path) -> None:
    fork_src = proj_dir / "forksdl"
    if not (fork_src / "CMakeLists.txt").is_file():
        return

    plat = context.host.sys_platform
    bld_dir = stage.parent / "forksdl-build"
    env = os.environ.copy()
    pc_dirs = sorted({str(p.parent) for p in stage.rglob("*.pc")})
    if pc_dirs:
        prev = env.get("PKG_CONFIG_PATH", "")
        env["PKG_CONFIG_PATH"] = os.pathsep.join([*pc_dirs, *([prev] if prev else [])])

    cmake_bin = find_cmake() or "cmake"
    if not (bld_dir / "CMakeCache.txt").is_file():
        cfg_cmd = [
            cmake_bin,
            "-S", str(fork_src),
            "-B", str(bld_dir),
            f"-DCMAKE_INSTALL_PREFIX={stage}",
            f"-DCMAKE_PREFIX_PATH={stage}",
        ]
        if plat == "win32":
            cfg_cmd += ["-DCMAKE_INSTALL_LIBDIR=lib/x64", "-DCMAKE_INSTALL_BINDIR=lib/x64"]
        else:
            cfg_cmd.append("-DCMAKE_BUILD_TYPE=RelWithDebInfo")
            fp_flag = "-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer" if (plat != "darwin" and context.host.arch == "x64") else "-fno-omit-frame-pointer"
            cfg_cmd.append(f"-DCMAKE_C_FLAGS={fp_flag}")
            if plat == "darwin":
                cfg_cmd.append("-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64")
        run_cmd(proj_dir, cfg_cmd, env=env)
    build_cmd = [cmake_bin, "--build", str(bld_dir), "--parallel"]
    if plat == "win32":
        build_cmd += ["--config", "RelWithDebInfo"]
    run_cmd(proj_dir, build_cmd, env=env)
    inst_cmd = [cmake_bin, "--install", str(bld_dir)]
    if plat == "win32":
        inst_cmd += ["--config", "RelWithDebInfo"]
    run_cmd(proj_dir, inst_cmd, env=env)
    _make_pc_relocatable(stage)


def do_doctor(context, proj, proj_dir: Path) -> None:
    if getattr(context.options, "skip_build_checks", False):
        return
    plat = context.host.sys_platform
    needed: list[str] = []
    if plat in ("linux", "steamrt"):
        needed = ["cmake", "gcc", "g++", "pkg-config"]
    elif plat == "darwin":
        needed = ["cmake", "hdiutil"]
    elif plat == "win32":
        needed = ["cmake"]
    require_tools(proj.name, needed)


def do_setup(context, proj, proj_dir: Path) -> None:
    if _uses_system_sdl(context):
        logger.info("[sdl] System SDL3 is used (distro/steamrt); skipping upstream SDL3 fetch.")
        return
    cfg_all = tomllib.loads((proj_dir / "meta" / "sdl.toml").read_text(encoding="utf-8"))
    cfg = cfg_all["sdl3"]
    cfg_img = cfg_all.get("sdl3_image")
    dl_dir = proj_dir / "download"
    plat = context.host.sys_platform
    if plat in ("linux", "steamrt"):
        download_file(cfg["linux_src_url"], dl_dir / f"SDL3-{cfg['version']}.tar.gz", sha256=cfg.get("linux_src_sha256", ""))
        if cfg_img:
            download_file(cfg_img["linux_src_url"], dl_dir / f"SDL3_image-{cfg_img['version']}.tar.gz", sha256=cfg_img.get("linux_src_sha256", ""))
    elif plat == "win32":
        download_file(cfg["win32_url"], dl_dir / f"SDL3-devel-{cfg['version']}-VC.zip", sha256=cfg.get("win32_sha256", ""))
        if cfg_img:
            download_file(cfg_img["win32_url"], dl_dir / f"SDL3_image-devel-{cfg_img['version']}-VC.zip", sha256=cfg_img.get("win32_sha256", ""))
    elif plat == "darwin":
        download_file(cfg["darwin_url"], dl_dir / f"SDL3-{cfg['version']}.dmg", sha256=cfg.get("darwin_sha256", ""))
        if cfg_img:
            download_file(cfg_img["darwin_url"], dl_dir / f"SDL3_image-{cfg_img['version']}.dmg", sha256=cfg_img.get("darwin_sha256", ""))


def do_build(context, proj, proj_dir: Path) -> None:
    stage = _stage_dir(context, proj_dir)
    plat = context.host.sys_platform

    if not _uses_system_sdl(context):
        cfg_all = tomllib.loads((proj_dir / "meta" / "sdl.toml").read_text(encoding="utf-8"))
        cfg = cfg_all["sdl3"]
        cfg_img = cfg_all.get("sdl3_image")
        dl_dir = proj_dir / "download"
        if plat in ("linux", "steamrt"):
            if not any(stage.rglob("sdl3.pc")):
                tarball = dl_dir / f"SDL3-{cfg['version']}.tar.gz"
                with tempfile.TemporaryDirectory() as tmp:
                    tmp_path = Path(tmp)
                    with tarfile.open(tarball, "r:gz") as tf:
                        tf.extractall(tmp_path)
                    src_dir = next(tmp_path.glob("SDL3-*"))
                    bld_dir = tmp_path / "build"
                    subprocess.run(
                        [
                            "cmake", "-S", str(src_dir), "-B", str(bld_dir),
                            "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_INSTALL_PREFIX={stage}",
                            "-DSDL_SHARED=ON", "-DSDL_STATIC=OFF", "-DSDL_TESTS=OFF", "-DSDL_EXAMPLES=OFF",
                        ],
                        check=True,
                    )
                    subprocess.run(["cmake", "--build", str(bld_dir), "--parallel"], check=True)
                    subprocess.run(["cmake", "--install", str(bld_dir)], check=True)
                _make_pc_relocatable(stage)
            if cfg_img and not (stage / "include" / "SDL3_image").is_dir():
                tarball_img = dl_dir / f"SDL3_image-{cfg_img['version']}.tar.gz"
                with tempfile.TemporaryDirectory() as tmp:
                    tmp_path = Path(tmp)
                    extract_archive(tarball_img, tmp_path)
                    src_dir = next(tmp_path.glob("SDL3_image-*"))
                    bld_dir = tmp_path / "bld"
                    subprocess.run(
                        [
                            "cmake", "-S", str(src_dir), "-B", str(bld_dir),
                            "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_INSTALL_PREFIX={stage}",
                            f"-DCMAKE_PREFIX_PATH={stage}",
                            "-DSDLIMAGE_SHARED=ON", "-DSDLIMAGE_STATIC=OFF",
                            "-DSDLIMAGE_TESTS=OFF", "-DSDLIMAGE_SAMPLES=OFF",
                        ],
                        check=True,
                    )
                    subprocess.run(["cmake", "--build", str(bld_dir), "--parallel"], check=True)
                    subprocess.run(["cmake", "--install", str(bld_dir)], check=True)
                _make_pc_relocatable(stage)
        elif plat == "win32":
            if not (stage / "include" / "SDL3").is_dir():
                archive = dl_dir / f"SDL3-devel-{cfg['version']}-VC.zip"
                extract_archive(archive, stage, strip_root=True)
            if cfg_img and not (stage / "include" / "SDL3_image").is_dir():
                archive_img = dl_dir / f"SDL3_image-devel-{cfg_img['version']}-VC.zip"
                with tempfile.TemporaryDirectory() as tmp:
                    tmp_path = Path(tmp)
                    extract_archive(archive_img, tmp_path, strip_root=True)
                    shutil.copytree(tmp_path, stage, dirs_exist_ok=True)
            for unused_arch in ("x86", "arm64"):
                unused_dir = stage / "lib" / unused_arch
                if unused_dir.is_dir():
                    shutil.rmtree(unused_dir)
        elif plat == "darwin":
            fw_dst = stage / "SDL3.framework"
            if not fw_dst.is_dir():
                dmg = dl_dir / f"SDL3-{cfg['version']}.dmg"
                with tempfile.TemporaryDirectory() as mnt:
                    subprocess.run(["hdiutil", "attach", "-nobrowse", "-readonly", "-mountpoint", mnt, str(dmg)], check=True)
                    try:
                        mnt_path = Path(mnt)
                        candidates = sorted(
                            p for p in mnt_path.rglob("SDL3.framework")
                            if p.is_dir() and ("macos" in str(p).lower() or p.parent == mnt_path)
                        )
                        if not candidates:
                            raise FileNotFoundError(f"SDL3.framework not found in {dmg.name}")
                        stage.mkdir(parents=True, exist_ok=True)
                        shutil.copytree(candidates[0], fw_dst, symlinks=True)
                    finally:
                        subprocess.run(["hdiutil", "detach", mnt], check=False)

    _build_forksdl(context, proj_dir, stage)


def do_test(context, proj, proj_dir: Path) -> None:
    stage = _stage_dir(context, proj_dir)
    bld_dir = stage.parent / "forksdl-build"
    if not bld_dir.is_dir():
        logger.info(f"[sdl] forksdl build dir not found at {bld_dir}; skipping tests.")
        return
    cmake_bin = find_cmake()
    ctest_bin = str(Path(cmake_bin).with_name("ctest.exe" if context.host.sys_platform == "win32" else "ctest")) if cmake_bin else "ctest"
    if not Path(ctest_bin).is_file():
        ctest_bin = "ctest"
    cmd = [ctest_bin, "--test-dir", str(bld_dir), "--output-on-failure"]
    if getattr(context.options, "without_gpu", False):
        cmd += ["-LE", "gpu"]
    if getattr(context.options, "stress", False):
        cmd += ["-L", "stress"]
    env = os.environ.copy()
    if context.host.sys_platform == "win32":
        cmd += ["-C", "RelWithDebInfo"]
        dll_dirs = [str(d) for d in (stage / "lib" / "x64", stage / "bin") if d.is_dir()]
        if dll_dirs:
            env["PATH"] = os.pathsep.join([*dll_dirs, env.get("PATH", "")])
    run_cmd(proj_dir, cmd, env=env)


def do_install(context, proj, proj_dir: Path) -> None:
    stage = _stage_dir(context, proj_dir)
    if not stage.is_dir():
        raise FileNotFoundError(f"[sdl] Staged output not found at {stage}. Run 'manage.py build sdl' first.")
    inst_dir = get_project_install_dir(context, proj.name)
    if inst_dir.exists():
        shutil.rmtree(inst_dir)
    shutil.copytree(stage, inst_dir, symlinks=True)
    if (proj_dir / "forksdl" / "LICENSE.txt").is_file():
        shutil.copy2(proj_dir / "forksdl" / "LICENSE.txt", inst_dir / "LICENSE")
    logger.info(f"[sdl] Installed {stage} -> {inst_dir}")
