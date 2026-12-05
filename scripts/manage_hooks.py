# ASS SDL - manage.py per-project hooks (SDL3 prebuilt/source)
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

import logging
import shutil
import subprocess
import sys
import tarfile
import tempfile
import tomllib
import zipfile
from pathlib import Path

from manage_lib.build_helpers import get_project_install_dir, require_tools
from manage_lib.utils import download_file

logger = logging.getLogger(__name__)


def _load_sdl_cfg(proj_dir: Path) -> dict:
    with (proj_dir / "meta" / "sdl.toml").open("rb") as f:
        return tomllib.load(f)["sdl3"]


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
    return context.options.profile == "distro" or context.host.sys_platform == "steamrt"


def do_doctor(context, proj, proj_dir: Path) -> None:
    if _uses_system_sdl(context):
        return
    if getattr(context.options, "skip_build_checks", False):
        return
    plat = context.host.sys_platform
    needed: list[str] = []
    if plat in ("linux", "steamrt"):
        needed = ["cmake", "gcc", "g++", "pkg-config"]
    elif plat == "darwin":
        needed = ["hdiutil"]
    require_tools(proj.name, needed)


def do_setup(context, proj, proj_dir: Path) -> None:
    if _uses_system_sdl(context):
        logger.info("[sdl] System SDL3 is used unconditionally (distro/steamrt); skipping fetch.")
        return
    cfg = _load_sdl_cfg(proj_dir)
    dl_dir = proj_dir / "downloads"
    plat = context.host.sys_platform
    if plat in ("linux", "steamrt"):
        download_file(cfg["linux_src_url"], dl_dir / f"SDL3-{cfg['version']}.tar.gz", sha256=cfg.get("linux_src_sha256", ""))
    elif plat == "win32":
        download_file(cfg["win32_url"], dl_dir / f"SDL3-devel-{cfg['version']}-VC.zip", sha256=cfg.get("win32_sha256", ""))
    elif plat == "darwin":
        download_file(cfg["darwin_url"], dl_dir / f"SDL3-{cfg['version']}.dmg", sha256=cfg.get("darwin_sha256", ""))


def do_build(context, proj, proj_dir: Path) -> None:
    if _uses_system_sdl(context):
        logger.info("[sdl] System SDL3 is used unconditionally (distro/steamrt); skipping build.")
        return
    cfg = _load_sdl_cfg(proj_dir)
    dl_dir = proj_dir / "downloads"
    stage = _stage_dir(context, proj_dir)
    plat = context.host.sys_platform

    if plat in ("linux", "steamrt"):
        if any(stage.rglob("sdl3.pc")):
            logger.info(f"[sdl] Already built in {stage}")
            return
        tarball = dl_dir / f"SDL3-{cfg['version']}.tar.gz"
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            with tarfile.open(tarball, "r:gz") as tf:
                tf.extractall(tmp_path)
            src_dir = next(tmp_path.glob("SDL3-*"))
            bld_dir = tmp_path / "build"
            subprocess.run(
                [
                    "cmake",
                    "-S", str(src_dir),
                    "-B", str(bld_dir),
                    "-DCMAKE_BUILD_TYPE=Release",
                    f"-DCMAKE_INSTALL_PREFIX={stage}",
                    "-DSDL_SHARED=ON",
                    "-DSDL_STATIC=OFF",
                    "-DSDL_TESTS=OFF",
                    "-DSDL_EXAMPLES=OFF",
                ],
                check=True,
            )
            subprocess.run(["cmake", "--build", str(bld_dir), "--parallel"], check=True)
            subprocess.run(["cmake", "--install", str(bld_dir)], check=True)
        # Make sdl3.pc relocatable across CI runners and local prebuilts/ directories
        for pc_file in stage.rglob("*.pc"):
            rel_depth = len(pc_file.parent.relative_to(stage).parts)
            rel_prefix = "${pcfiledir}" + ("/.." * rel_depth)
            lines = pc_file.read_text(encoding="utf-8").splitlines()
            new_lines = [f"prefix={rel_prefix}" if l.startswith("prefix=") else l for l in lines]
            pc_file.write_text("\n".join(new_lines) + "\n", encoding="utf-8")
        return

    if plat == "win32":
        if (stage / "include").is_dir():
            logger.info(f"[sdl] Already staged in {stage}")
            return
        archive = dl_dir / f"SDL3-devel-{cfg['version']}-VC.zip"
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            with zipfile.ZipFile(archive, "r") as zf:
                zf.extractall(tmp_path)
            inner = next(tmp_path.glob("SDL3-*"), tmp_path)
            if stage.exists():
                shutil.rmtree(stage)
            shutil.copytree(inner, stage)
        return

    if plat == "darwin":
        fw_dst = stage / "SDL3.framework"
        if fw_dst.is_dir():
            logger.info(f"[sdl] Already staged at {fw_dst}")
            return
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
                    entries = [p.name for p in mnt_path.iterdir()]
                    raise FileNotFoundError(f"SDL3.framework not found in {dmg.name} (root entries: {entries})")
                fw_src = candidates[0]
                stage.mkdir(parents=True, exist_ok=True)
                shutil.copytree(fw_src, fw_dst, symlinks=True)
            finally:
                subprocess.run(["hdiutil", "detach", mnt], check=False)


def do_install(context, proj, proj_dir: Path) -> None:
    if _uses_system_sdl(context):
        logger.info("[sdl] System SDL3 is used unconditionally (distro/steamrt); skipping install.")
        return
    stage = _stage_dir(context, proj_dir)
    if not stage.is_dir():
        raise FileNotFoundError(f"[sdl] Staged SDL3 not found at {stage}. Run 'manage.py build sdl' first.")
    inst_dir = get_project_install_dir(context, proj.name)
    if inst_dir.exists():
        shutil.rmtree(inst_dir)
    shutil.copytree(stage, inst_dir, symlinks=True)
    logger.info(f"[sdl] Installed {stage} -> {inst_dir}")
