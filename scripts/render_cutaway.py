#!/usr/bin/env python3
"""Render a calibrated LIFUD floor plan to a reproducible PNG."""

import argparse
import filecmp
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

from plan_scene import OpeningError, appearance, load_object, prepare_scene


PROFILES = {
    (1063, 702): ("1834cfaca3e838f7d5d5c575bdc569f84bd3da5c90ed67a31c4acc4d51f98b5f", ()),
    (1139, 766): ("e6e688d3a0fb53cc3f2e4badd63d0018593440f82bbd5bfabd953e7484acdd7e", ("-DLIFUD_CHENGDU",)),
}
DEFAULT_INPUT = Path("/home/ubuntu/户型图.png")
DEFAULT_OUTPUT = Path("/home/ubuntu/办公室3D建筑剖视图.png")
OUTPUT_SIZE = (1840, 1250)
RENDERER_SOURCE = Path(__file__).with_name("render_scene.cpp")
PNG_HEADER = b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR"


class UnsupportedPlan(RuntimeError):
    """The input is not an original PNG for a calibrated office."""


class MissingDependency(RuntimeError):
    """The local renderer could not be built."""


def png_size(path):
    with path.open("rb") as image:
        header = image.read(24)
    if len(header) == 24 and header.startswith(PNG_HEADER):
        return struct.unpack(">II", header[16:])
    return None


def build_renderer(destination, flags):
    compiler = shutil.which("g++")
    if compiler is None:
        raise MissingDependency("需要安装 g++（支持 C++17 和 OpenMP）。")

    result = subprocess.run(
        [
            compiler, "-O3", "-std=c++17", "-fopenmp", *flags, str(RENDERER_SOURCE),
            "-lpng", "-o", str(destination),
        ],
        capture_output=True,
        text=True,
    )
    if result.returncode:
        raise MissingDependency(
            "无法编译渲染器。请检查 g++、OpenMP 和 libpng 开发库。\n"
            + result.stderr.strip()
        )


def validate_source(source, renderer, reference_hash):
    decoded = subprocess.run(
        [str(renderer), "--decode-reference", str(source)],
        capture_output=True,
    )
    if decoded.returncode:
        details = decoded.stderr.decode("utf-8", errors="replace").strip()
        raise UnsupportedPlan(f"无法读取参考户型 PNG。{details}")
    if hashlib.sha256(decoded.stdout).hexdigest() != reference_hash:
        raise UnsupportedPlan("上传图与已校准的户型图不匹配。")


def render(source, output, geometry=None, look=None):
    if source.resolve() == output.resolve():
        raise RuntimeError("请输入与源图不同的输出路径。")
    if output.suffix.lower() != ".png":
        raise RuntimeError("输出文件名需要使用 .png 后缀。")
    if not source.is_file():
        raise UnsupportedPlan(f"找不到输入户型图 {source}")
    size = png_size(source)
    if not size or not (100 <= size[0] <= 5000 and 100 <= size[1] <= 5000):
        raise UnsupportedPlan("户型图 PNG 尺寸或格式无效。")
    if look and size != OUTPUT_SIZE:
        raise UnsupportedPlan("请先选择由技能生成的 1840 × 1250 PNG。")
    profile = None if geometry or look else PROFILES.get(size)
    if not profile and not (geometry or look):
        raise UnsupportedPlan("此户型需要先提取几何，再用 --geometry 渲染。")

    with tempfile.TemporaryDirectory(prefix="lifud-render-") as build_dir:
        workspace = Path(build_dir)
        parameters = []
        try:
            if geometry:
                scene = workspace / "scene.boxes"
                prepare_scene(load_object(geometry), size, scene)
                parameters = [str(scene)]
            elif look:
                parameters = [str(item) for item in appearance(load_object(look))]
        except OpeningError:
            raise
        except (ValueError, OverflowError, RecursionError) as error:
            raise UnsupportedPlan(str(error)) from error

        renderer = workspace / "renderer"
        build_renderer(renderer, profile[1] if profile else ())
        if profile:
            validate_source(source, renderer, profile[0])

        output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=".lifud-render-", dir=output.parent) as render_dir:
            candidate = Path(render_dir) / "cutaway.png"
            argv = [str(renderer), str(candidate), "1", *parameters]
            if look:
                argv = [str(renderer), "--grade", str(source), str(candidate), *parameters]
            result = subprocess.run(argv)
            if result.returncode:
                raise RuntimeError(f"本地渲染失败，退出码 {result.returncode}。")
            if png_size(candidate) != OUTPUT_SIZE:
                raise RuntimeError("渲染文件未通过 1840 × 1250 PNG 校验。")
            if not output.is_file() or not filecmp.cmp(candidate, output, shallow=False):
                os.replace(candidate, output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=DEFAULT_INPUT, help="Reference floor-plan PNG")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="Final cutaway PNG")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--geometry", type=Path, help="Validated geometric transcription JSON")
    mode.add_argument("--appearance", type=Path, help="Color and lighting adjustment JSON")
    args = parser.parse_args()
    source = args.input.expanduser()
    output = args.output.expanduser().absolute()
    try:
        render(source, output, args.geometry, args.appearance)
    except OpeningError as error:
        parser.exit(9, f"{error}\n")
    except UnsupportedPlan as error:
        parser.exit(2, f"{error}\n")
    except MissingDependency as error:
        parser.exit(4, f"{error}\n")
    except (OSError, RuntimeError) as error:
        parser.exit(1, f"{error}\n")
    print(output)


if __name__ == "__main__":
    main()
