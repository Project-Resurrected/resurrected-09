"""Ties the DLL a game check ran against to the commit it was built from (#204).

`stamp(ctx)` returns one line for the run's results: the repository's HEAD commit (with a "dirty tree" mark when tracked files
differ from it), the sha256 of the installed 09-rules.dll, and the sha256 of the DLL the repository's own build
(plugin/build/Release) holds. The two hashes being equal says the installed DLL is that build; the commit says what that
build was made from, provided the working tree was clean when it was built.
"""
import hashlib
import subprocess
from pathlib import Path

PLUGIN_DLL = "09-rules.dll"


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def git(repo: Path, *args: str) -> str:
    return subprocess.run(["git", "-C", str(repo), *args], capture_output=True, text=True, check=True).stdout.strip()


def describe(installed: Path, built: Path, repo: Path) -> str:
    """The stamp line for an installed DLL, the build's DLL and a repository checkout."""
    inst = sha256(installed) if installed.is_file() else None
    made = sha256(built) if built.is_file() else None
    commit = git(repo, "rev-parse", "HEAD")
    dirty = bool(git(repo, "status", "--porcelain", "--untracked-files=no"))
    return (f"build commit {commit}{' (dirty tree)' if dirty else ''}; installed {PLUGIN_DLL} sha256 {inst}; "
            f"repo build sha256 {made}; {'same DLL' if inst and inst == made else 'DIFFERENT DLL'}")


def stamp(ctx) -> str:
    installed = Path(ctx.cfg.mod_dir(ctx.slot)) / "d2rloader" / "plugins" / PLUGIN_DLL
    repo = Path(git(Path(__file__).resolve().parent, "rev-parse", "--show-toplevel"))
    return describe(installed, repo / "plugin" / "build" / "Release" / PLUGIN_DLL, repo)
