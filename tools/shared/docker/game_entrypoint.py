import argparse
import os
import shutil
import tempfile
from dataclasses import dataclass, field, fields
from pathlib import Path
from subprocess import check_call, run
from typing import Any, Self

from shared.packaging import create_zip
from shared.paths import REPO_DIR, TOOLS_DIR
from shared.tombstones import TOMBSTONES_PATH, write_tombstones
from shared.versioning import generate_package_name, generate_version

# Lists the files a PortMaster package ships, one path per line.
SHIP_LIST_PATH = "ship-files.txt"

# Files of the original games among the assets the other platforms ship. The
# PortMaster package leaves them out: players bring their own copies.
ORIGINAL_GAME_FILES = (
    "games/tr1-demo-pc/levels/",
    "games/tr2/music/",
    "games/tr2-gm/levels/",
    "games/tr2-gm/main.sfx",
)


@dataclass
class BaseOptions:
    platform: str

    @property
    def build_root(self) -> Path:
        return Path(f"/app/build/trx/{self.platform}/")

    @property
    def version(self) -> str:
        return generate_version()

    @classmethod
    def from_args(cls, args: argparse.Namespace) -> Self:
        cls_fields = [field.name for field in fields(cls)]
        filtered_args = vars(args)
        filtered_args = {
            k: v for k, v in filtered_args.items() if k in cls_fields
        }
        return cls(**filtered_args)


@dataclass
class PackageOptions(BaseOptions):
    platform: str

    @property
    def default_stem(self) -> str:
        return generate_package_name(
            engine_version=self.version,
            platform=self.platform,
        )

    @property
    def ship_dirs(self) -> list[Path]:
        # The browser build carries the ship files inside TRX.data.
        if self.platform in ("win-installer", "webgl"):
            return []
        return [Path("/app/data/trx/ship/")]

    @property
    def ship_prefix(self) -> str:
        # PortMaster unpacks a launcher next to a directory of the port's own.
        if self.platform == "portmaster":
            return "trx/"
        return ""

    def is_left_out(self, ship_path: str) -> bool:
        return self.platform == "portmaster" and ship_path.startswith(
            ORIGINAL_GAME_FILES
        )

    @property
    def release_zip_files(self) -> list[tuple[Path, str]]:
        if self.platform == "linux":
            return [(self.build_root / "TRX", "TRX")]
        elif self.platform == "portmaster":
            port_dir = TOOLS_DIR / "portmaster"
            return [
                (port_dir / "TRX.sh", "TRX.sh"),
                (self.build_root / "TRX", "trx/TRX"),
                (port_dir / "README.md", "trx/README.md"),
                (port_dir / "port.json", "trx/port.json"),
                (port_dir / "gameinfo.xml", "trx/gameinfo.xml"),
                (port_dir / "screenshot.png", "trx/screenshot.png"),
                (port_dir / "cover.png", "trx/cover.png"),
                (port_dir / "trx.gptk", "trx/trx.gptk"),
                (REPO_DIR / "COPYING.md", "trx/licenses/TRX-COPYING.md"),
                (port_dir / "out/SOURCE.txt", "trx/licenses/SOURCE.txt"),
            ] + [
                (path, f"trx/licenses/{path.name}")
                for path in sorted((port_dir / "licenses").iterdir())
            ]

        elif self.platform in ("win", "win32"):
            return [(self.build_root / "TRX.exe", "TRX.exe")]
        elif self.platform == "webgl":
            emscripten_dir = TOOLS_DIR / "shared/emscripten"
            return [
                (self.build_root / "TRX.js", "trx-engine.js"),
                (self.build_root / "TRX.wasm", "TRX.wasm"),
                (self.build_root / "TRX.data", "TRX.data"),
                (emscripten_dir / "trx-adapter.js", "trx-adapter.js"),
                (emscripten_dir / "trx-adapter.d.ts", "trx-adapter.d.ts"),
            ]
        elif self.platform == "win-installer":
            return [
                (
                    TOOLS_DIR / "installer/out/TRX_Installer.exe",
                    generate_package_name(
                        engine_version=self.version,
                        platform=self.platform,
                    )
                    + ".exe",
                )
            ]

        return []


@dataclass
class BuildOptions(BaseOptions):
    target: str
    meson_args: list[str] = field(default_factory=list)

    strip_tool = "strip"
    upx_tool = "upx"

    @property
    def build_args(self) -> list[str]:
        if self.platform in ("win", "win32"):
            docker_dir = {"win": "game-win", "win32": "game-win32"}
            return [
                "--cross",
                f"/app/tools/shared/docker/{docker_dir[self.platform]}"
                "/meson_linux_mingw32.txt",
            ]
        if self.platform == "webgl":
            return [
                "--cross",
                "/app/tools/shared/docker/game-webgl/meson_emscripten.txt",
            ]
        if self.platform == "portmaster":
            return [
                "--cross",
                "/app/tools/shared/docker/game-portmaster/meson_linux_aarch64.txt",
                "-Dgl_api=gles",
                "-Dface_buttons=nintendo",
            ]
        return []

    @property
    def strippable_exes(self) -> list[Path]:
        # UPX leaves the handhelds a slower start for little room saved, so
        # their release only loses its symbols.
        if self.platform == "portmaster":
            return [self.build_root / "TRX"]
        return []

    @property
    def compressable_exes(self) -> list[Path]:
        if self.platform == "linux":
            return [self.build_root / f"TRX"]
        elif self.platform in ("win", "win32"):
            return [self.build_root / f"TRX.exe"]
        return []

    @property
    def build_target(self) -> Path:
        return Path(f"src/")


def compress_exe(options: BuildOptions, path: Path) -> None:
    if run([options.upx_tool, "-t", str(path)]).returncode != 0:
        check_call([options.strip_tool, str(path)])
        check_call([options.upx_tool, str(path)])


class BaseCommand:
    name: str = NotImplemented
    # argparse reads this as a boolean, which NotImplemented refuses to be
    help: str | None = None

    def decorate_parser(self, parser: argparse.ArgumentParser) -> None:
        pass

    def run(self, args: argparse.Namespace) -> None:
        raise NotImplementedError("not implemented")


class BuildCommand(BaseCommand):
    name = "build"

    def decorate_parser(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("--platform")
        parser.add_argument(
            "--target",
            choices=["debug", "release", "debugoptim"],
            required=True,
        )
        parser.add_argument(
            "--meson-arg",
            dest="meson_args",
            action="append",
            default=[],
        )

    def run(self, args: argparse.Namespace) -> None:
        options = BuildOptions.from_args(args)
        pkg_config_path = os.environ.get("PKG_CONFIG_PATH")

        if not (options.build_root / "build.ninja").exists():
            command: list[str | Path] = [
                "meson",
                "setup",
                "--buildtype",
                options.target,
                *options.build_args,
                *options.meson_args,
                options.build_root,
                options.build_target,
            ]
            if pkg_config_path:
                command.extend(["--pkg-config-path", pkg_config_path])
            check_call(command)
        check_call(["meson", "compile", f"TRX"], cwd=options.build_root)

        if options.target == "release":
            for exe_path in options.compressable_exes:
                compress_exe(options, exe_path)
            for exe_path in options.strippable_exes:
                check_call(
                    [os.environ.get("STRIP", options.strip_tool), str(exe_path)]
                )


class PackageCommand(BaseCommand):
    name = "package"

    def decorate_parser(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("--platform")
        parser.add_argument("-o", "--output", type=Path)
        parser.add_argument("--no-zip", action="store_true")

    def run(self, args: argparse.Namespace) -> None:
        options = PackageOptions.from_args(args)
        run_package(options=options, output=args.output, no_zip=args.no_zip)


def run_package(
    options: PackageOptions, output: Path | None, no_zip: bool
) -> None:
    if output:
        zip_path = output
        if zip_path.suffix.lower() != ".zip" and not no_zip:
            zip_path /= options.default_stem + ".zip"
    else:
        zip_path = Path()
        if no_zip:
            zip_path /= options.default_stem
        else:
            zip_path /= options.default_stem + ".zip"

    source_files: list[tuple[Path, str] | Path] = []

    for ship_dir in options.ship_dirs:
        stack = [ship_dir]
        while stack:
            current = stack.pop()
            for item in current.iterdir():
                try:
                    real = item.resolve(strict=True)
                except FileNotFoundError:
                    continue  # broken link, ignore
                ship_path = str(item.relative_to(ship_dir))
                if real.is_file():
                    if not options.is_left_out(ship_path):
                        source_files.append(
                            (real, options.ship_prefix + ship_path)
                        )
                elif real.is_dir():
                    stack.append(item)

    for path in options.release_zip_files:
        source_files.append(path)

    with tempfile.TemporaryDirectory(prefix="trx-tombstones-") as tmp_dir:
        for ship_dir in options.ship_dirs:
            tombstones_path = Path(tmp_dir) / TOMBSTONES_PATH
            write_tombstones(REPO_DIR, ship_dir, tombstones_path)
            source_files.append(
                (tombstones_path, options.ship_prefix + TOMBSTONES_PATH)
            )

        # The files the port ships, as opposed to the game data the player
        # adds next to them, for tools that mirror the engine's own files.
        if options.platform == "portmaster":
            ship_list_path = Path(tmp_dir) / SHIP_LIST_PATH
            ship_list_path.write_text(
                "".join(
                    name.removeprefix(options.ship_prefix) + "\n"
                    for name in sorted(
                        entry[1]
                        for entry in source_files
                        if isinstance(entry, tuple)
                        and entry[1].startswith(options.ship_prefix)
                    )
                )
            )
            source_files.append(
                (ship_list_path, options.ship_prefix + SHIP_LIST_PATH)
            )

        if no_zip:
            for src_path, dst_name in source_files:
                dst_path = zip_path / dst_name
                dst_path.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(src_path, dst_path)
        else:
            zip_path.parent.mkdir(parents=True, exist_ok=True)
            # Handhelds have slow Wi-Fi and unpack once, so their package is
            # packed small.
            create_zip(
                zip_path,
                source_files,
                compresslevel=9 if options.platform == "portmaster" else None,
            )
    print(f"Created {zip_path}")


def parse_args(
    commands: dict[str, BaseCommand], **kwargs
) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Docker entrypoint")
    subparsers = parser.add_subparsers(dest="action", help="Subcommands")
    parser.set_defaults(action="build", command=commands["build"])
    parser.set_defaults(**kwargs)

    for command in commands.values():
        subparser = subparsers.add_parser(command.name, help=command.help)
        command.decorate_parser(subparser)
        subparser.set_defaults(command=command)
        subparser.set_defaults(**kwargs)
    result = parser.parse_args()
    return result


def main(**kwargs: Any) -> None:
    commands = {
        command_cls.name: command_cls()
        for command_cls in BaseCommand.__subclasses__()
    }
    args = parse_args(commands, **kwargs)
    args.command.run(args)
