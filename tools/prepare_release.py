"""Prepares a release PR and recognises a release (docs/releasing.md). It never tags, publishes or touches the launcher feed.

    python tools/prepare_release.py --bump patch|minor|major|X.Y.Z[-suffix] [--dry-run] [--date YYYY-MM-DD]
    python tools/prepare_release.py --detect BASE [--head REF]

--bump edits the working tree: the version at every place in SITES, changelog.d/ folded into CHANGELOG.md under
`### <version> (<date>)`, and, when release.toml has stage.notes, a draft of the player notes (only when missing) without
issue numbers or links. A keyword bumps the published version. A version that is not published yet (no tag on origin) is
kept, so a rerun folds the newer fragments into the same section.

--detect prints the version when HEAD (or --head) is a release against BASE; else it says why not and exits 1.

Adapted from PD2 Resurrected's tools/prepare_release.py.
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import re
import subprocess
import sys
import tomllib
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import toolkit_boot  # noqa: E402

VERSION = r"(\d+)\.(\d+)\.(\d+)(-[0-9A-Za-z.]+)?"
NOTES_LEAK = re.compile(r"#\d|https?://|\]\(")  # player notes carry no issue numbers or links


def full(version: str) -> str:
    return version


def core(version: str) -> str:
    return version.split("-")[0]


def badge(version: str) -> str:
    return version.replace("-", "--")  # shields.io's spelling of a hyphen


# Every place the version is written: file, pattern (group 1 is the version, found exactly once), its spelling there.
SITES = [
    ("mod.json", r'"version": "([^"]+)"', full),
    ("plugin/CMakeLists.txt", r'set\(R09_RULES_VERSION "([^"]+)"', full),
    ("README.md", r'alt="Release: ([^"]+)"', full),
    ("README.md", r"badge/release-([0-9A-Za-z.-]+)-B58A54", badge),
    ("README.md", r"\*\*Now:\*\* the (\d+\.\d+\.\d+) alpha", core),  # shortcut: says "alpha"; reword it with the last one
]


class NotARelease(ValueError):
    pass


def parse(version: str) -> tuple[int, int, int, str]:
    m = re.fullmatch(VERSION, version)
    if not m:
        raise ValueError(f"version {version!r} is not like 0.1.0 or 0.1.0-alpha")
    return int(m[1]), int(m[2]), int(m[3]), m[4] or ""


def newer(version: str, old: str) -> bool:
    """A higher MAJOR.MINOR.PATCH, or the same one without its suffix."""
    a, b = parse(version), parse(old)
    return (*a[:3], not a[3]) > (*b[:3], not b[3])


def next_version(current: str, bump: str) -> str:
    if bump not in ("major", "minor", "patch"):
        parse(bump)
        return bump
    major, minor, patch, suffix = parse(current)
    new = {"major": (major + 1, 0, 0), "minor": (major, minor + 1, 0), "patch": (major, minor, patch + 1)}[bump]
    return ".".join(map(str, new)) + suffix


def published(version: str, root: Path = ROOT) -> bool:
    """Whether origin has the tag v<version>. A failed lookup is an error, never a no."""
    r = subprocess.run(["git", "ls-remote", "--exit-code", "--tags", "origin", f"refs/tags/v{version}"],
                       cwd=root, capture_output=True, text=True)
    if r.returncode not in (0, 2):
        raise RuntimeError(f"git ls-remote failed: {r.stderr.strip()}")
    return r.returncode == 0


def settings(text: str) -> tuple[str, str, str]:
    """changelog file, fragments folder and notes file ('' for none) of a release.toml."""
    config = tomllib.loads(text)
    repos = config.get("repos", {})
    return repos.get("changelog", "CHANGELOG.md"), repos.get("fragments", "changelog.d"), config["stage"].get("notes", "")


def with_heading(changelog: str, version: str, day: str) -> str:
    """The changelog with a `### <version> (<day>)` section above the newest one, unless it has one."""
    if re.search(rf"^### {re.escape(version)} \(", changelog, re.M):
        return changelog
    start = re.search(r"^### ", changelog, re.M).start()
    return changelog[:start] + f"### {version} ({day})\n\n" + changelog[start:]


def player_notes(section: str) -> str:
    """A draft of the player notes from the changelog section: links keep their text, issue numbers go."""
    out = []
    for line in section.splitlines():
        line = re.sub(r"\[([^\]]+)\]\([^)]*\)", r"\1", line)
        line = re.sub(r"\s*\((?:#\d+[,; ]*)+\)", "", line)
        line = re.sub(r"\s*(?:https?://\S+|#\d+\b)", "", line)
        out.append("## " + line[5:] if line.startswith("#### ") else line.rstrip())
    return re.sub(r"\n{3,}", "\n\n", "\n".join(out)).strip() + "\n"


def set_version(root: Path, version: str) -> dict[str, str]:
    """{path: new text} for each file of SITES (nothing written)."""
    texts: dict[str, str] = {}
    for path, pattern, spell in SITES:
        text = texts.get(path) or (root / path).read_bytes().decode("utf-8")  # bytes: keep the file's line endings
        hits = list(re.finditer(pattern, text))
        if len(hits) != 1:
            raise ValueError(f"{path}: {len(hits)} matches of {pattern!r}, expected 1")
        start, end = hits[0].span(1)
        texts[path] = text[:start] + spell(version) + text[end:]
    return texts


def toolkit_changelog():
    """The pinned toolkit's release/changelog.py."""
    path = toolkit_boot.find(ROOT) / "release/changelog.py"
    spec = importlib.util.spec_from_file_location("toolkit_changelog", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def prepare(root: Path, bump: str, day: str, dry_run: bool = False, is_published=published) -> dict:
    """Bump, fold and draft the notes in the working tree; the plan, also for a dry run."""
    current = json.loads((root / "mod.json").read_text("utf-8"))["version"]
    if is_published(current):
        version = next_version(current, bump)
        if not newer(version, current):
            raise ValueError(f"{version} is not newer than the published {current}")
        if is_published(version):
            raise ValueError(f"v{version} is already published")
    elif bump in ("major", "minor", "patch", current):
        version = current
    else:
        raise ValueError(f"mod.json's {current} is prepared but not published: pass {current}, or publish it first")
    cl = toolkit_changelog()
    changelog, fragments, notes = settings((root / "release.toml").read_text("utf-8"))
    files = cl.fragment_files(root, fragments, changelog)
    text = with_heading((root / changelog).read_text("utf-8"), version, day)
    if files:
        text = cl.fold(text, version, [f.read_text("utf-8") for f in files])
    section = cl.notes_section(text, version)
    if not section:
        raise ValueError(f"no changelog entries for {version}: nothing to release")
    writes = set_version(root, version) | {changelog: text}
    kept = False
    if notes:
        notes = notes.replace("{version}", version)
        kept = bool(files) and (root / notes).is_file()
        draft = (root / notes).read_text("utf-8") if (root / notes).is_file() else player_notes(section)
        if NOTES_LEAK.search(draft):
            raise ValueError(f"{notes} has an issue number or link: player notes carry neither")
        writes[notes] = draft
    if not dry_run:
        for path, content in writes.items():
            (root / path).parent.mkdir(parents=True, exist_ok=True)
            (root / path).write_bytes(content.encode("utf-8"))
        for f in files:
            f.unlink()
    return {"version": version, "files": sorted(writes), "folded": [f.name for f in files], "section": section,
            "kept": notes if kept else ""}


def release_version(root: Path, base: str, head: str = "HEAD", is_published=published) -> str:
    """The version head releases against base; NotARelease says why it is none."""
    def read(path: str, ref: str = head) -> str:
        r = subprocess.run(["git", "show", f"{ref}:{path}"], cwd=root, capture_output=True)
        if r.returncode:
            raise NotARelease(f"{ref} has no {path}")
        return r.stdout.decode("utf-8")

    version, old = (json.loads(read("mod.json", ref))["version"] for ref in (head, base))
    if version != old and not newer(version, old):  # the same one again: its release failed, and this is the fix
        raise NotARelease(f"mod.json's version {version} is not newer than {old} on {base}")
    if is_published(version):
        raise NotARelease(f"v{version} is already published")
    for path, pattern, spell in SITES:
        found = re.findall(pattern, read(path))
        if found != [spell(version)]:
            raise NotARelease(f"{path} has version {found}, not {spell(version)}")
    changelog, fragments, notes = settings(read("release.toml"))
    if not re.search(rf"^### {re.escape(version)} \(", read(changelog), re.M):
        raise NotARelease(f"{changelog} has no '### {version} (<date>)' section")
    tree = subprocess.run(["git", "ls-tree", "--name-only", head, f"{fragments}/"], cwd=root, check=True,
                          capture_output=True, text=True).stdout.splitlines()
    left = [n for n in tree if n.endswith(".md") and not n.lower().endswith("/readme.md")]
    if left:  # merged after the preparation: prepare again
        raise NotARelease(f"unreleased fragments: {', '.join(left)}")
    if notes and NOTES_LEAK.search(read(notes.replace("{version}", version))):
        raise NotARelease("the player notes have an issue number or link")
    return version


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    what = parser.add_mutually_exclusive_group(required=True)
    what.add_argument("--bump")
    what.add_argument("--detect", metavar="BASE")
    parser.add_argument("--head", default="HEAD")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--date", default=date.today().isoformat())
    args = parser.parse_args(argv)
    try:
        if args.detect:
            print(release_version(ROOT, args.detect, args.head))
            return 0
        plan = prepare(ROOT, args.bump, args.date, args.dry_run)
    except (ValueError, RuntimeError, toolkit_boot.ToolkitUnavailable) as problem:
        print(f"prepare_release: {problem}", file=sys.stderr)
        return 1
    print(f"version: {plan['version']}")
    print(f"{'would change' if args.dry_run else 'changed'}: {', '.join(plan['files'])}")
    print(f"folded: {', '.join(plan['folded']) or 'none'}")
    if plan["kept"]:
        print(f"::warning::{plan['kept']} was there already: add what was folded now to it yourself")
    print(f"\n{plan['section']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
