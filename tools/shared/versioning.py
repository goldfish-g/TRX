import re
from pathlib import Path

from shared.git import Git


def generate_version(repo_dir: Path | None = None) -> str:
    git = Git(repo_dir=repo_dir)
    return (
        re.sub(
            "^trx-",
            "",
            git.get_branch_version(pattern="trx-*", branch=None),
        )
        or "?"
    )


def generate_package_name(engine_version: str, platform: str) -> str:
    platform = {
        "win": "Windows",
        "win32": "Windows_32-bit",
        "win-installer": "Windows_Installer",
        "webgl": "WebGL",
        "portmaster": "PortMaster",
    }.get(platform, platform.title())
    return "-".join(["TRX", engine_version, platform])
