"""The release PR tool and the guards of the publishing workflows. No game, no network."""
import json
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import prepare_release as pr

WORKFLOWS = pr.ROOT / ".github/workflows"
NEXT = "9.0.0-alpha"


def git(root, *args):
    return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.com", "-c", "core.autocrlf=false", *args],
                          cwd=root, check=True, capture_output=True, text=True).stdout.strip()


class PrepareTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.changelog, self.fragments, self.notes = pr.settings((pr.ROOT / "release.toml").read_text("utf-8"))
        for name in {"mod.json", "release.toml", self.changelog, *(site[0] for site in pr.SITES)}:
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(pr.ROOT / name, self.root / name)
        self.old = json.loads((self.root / "mod.json").read_text("utf-8"))["version"]
        self.fragment("1-a.md", "- Zombies are slower. ([#1](https://example.com/1))\n")
        git(self.root, "init", "-q", "-b", "main")
        self.commit()

    def fragment(self, name, text):
        (self.root / self.fragments).mkdir(exist_ok=True)
        (self.root / self.fragments / name).write_text(text, "utf-8")

    def commit(self):
        git(self.root, "add", "-A")
        git(self.root, "commit", "-qm", "x")

    def prepare(self, bump=NEXT, **kw):
        return pr.prepare(self.root, bump, "2030-01-02", is_published=lambda v: v == self.old, **kw)

    def detect(self, is_published=lambda v: False):
        return pr.release_version(self.root, "main", is_published=is_published)

    def test_a_prepared_tree_is_a_release_and_a_later_fragment_ends_that(self):
        git(self.root, "switch", "-qc", "next")
        self.prepare()
        self.commit()
        self.assertEqual(self.detect(), NEXT)
        self.assertIn(f"### {NEXT} (2030-01-02)\n\n- Zombies are slower.", (self.root / self.changelog).read_text("utf-8"))
        if self.notes:
            self.assertEqual((self.root / self.notes.replace("{version}", NEXT)).read_text("utf-8"), "- Zombies are slower.\n")
        with self.assertRaisesRegex(ValueError, "already published"):
            self.detect(lambda v: True)
        self.fragment("2-b.md", "- Fallen flee.\n")
        self.commit()
        with self.assertRaisesRegex(ValueError, "unreleased fragments.*2-b.md"):
            self.detect()
        self.prepare("patch")  # a rerun keeps the unpublished version and folds the new fragment into it
        self.commit()
        self.assertEqual(self.detect(), NEXT)
        text = (self.root / self.changelog).read_text("utf-8")
        self.assertEqual(text.count(f"### {NEXT} "), 1)
        self.assertLess(text.index("Fallen flee"), text.index(f"### {self.old} "))

    def test_a_fix_after_a_failed_release_keeps_the_version(self):
        self.prepare()
        self.commit()  # main now has the version, and its release failed: no tag
        git(self.root, "switch", "-qc", "next")
        self.fragment("2-b.md", "- Fallen flee.\n")
        self.assertEqual(bool(self.prepare("patch")["kept"]), bool(self.notes))
        self.commit()
        self.assertEqual(self.detect(), NEXT)
        with self.assertRaisesRegex(ValueError, "already published"):
            self.detect(lambda v: True)

    def test_a_version_site_left_behind_is_refused(self):
        for path, pattern, spell in pr.SITES:
            with self.subTest(path=path, pattern=pattern):
                git(self.root, "switch", "-qC", "next", "main")
                self.prepare()
                file = self.root / path
                text = file.read_bytes().decode("utf-8")
                start, end = re.search(pattern, text).span(1)
                file.write_bytes((text[:start] + spell(self.old) + text[end:]).encode("utf-8"))
                self.commit()
                with self.assertRaises(ValueError):
                    self.detect()

    def test_a_dry_run_and_a_refusal_change_nothing(self):
        self.prepare(dry_run=True)
        with self.assertRaisesRegex(ValueError, "not newer"):
            self.prepare("0.0.1")
        with self.assertRaisesRegex(ValueError, "prepared but not published"):
            pr.prepare(self.root, "8.0.0", "2030-01-02", is_published=lambda v: False)
        self.assertEqual(git(self.root, "status", "--porcelain"), "")

    def test_nothing_to_release_is_refused(self):
        (self.root / self.fragments / "1-a.md").unlink()
        with self.assertRaisesRegex(ValueError, "nothing to release"):
            self.prepare()

    def test_versions(self):
        self.assertEqual([pr.next_version("0.1.2-alpha", b) for b in ("patch", "minor", "major", "1.0.0")],
                         ["0.1.3-alpha", "0.2.0-alpha", "1.0.0-alpha", "1.0.0"])
        self.assertTrue(pr.newer("0.10.0-alpha", "0.9.0-alpha") and pr.newer("1.0.0", "1.0.0-rc.1"))
        self.assertFalse(pr.newer("1.0.0-beta", "1.0.0-alpha") or pr.newer("1.0.0-alpha", "1.0.0"))
        with self.assertRaises(ValueError):
            pr.next_version("0.1.0", "1.0")


def job(text, name):
    return re.search(rf"^  {name}:\n(.*?)(?=^  [\w-]+:\n|\Z)", text.split("\njobs:\n", 1)[1], re.M | re.S)[1]


class WorkflowTests(unittest.TestCase):
    """Only a validated promotion on main may publish, and only the publish job sees the feed token."""
    release = (WORKFLOWS / "release.yml").read_text("utf-8")
    auto = (WORKFLOWS / "release-auto.yml").read_text("utf-8")
    caller = ("(github.event_name == 'workflow_dispatch' || (github.event_name == 'push' && github.workflow_ref == "
              "format('{0}/.github/workflows/release-auto.yml@refs/heads/main', github.repository)))")

    def test_release_only_from_main_and_dry_by_default(self):
        build, publish = job(self.release, "build"), job(self.release, "publish")
        self.assertIn(f"if: github.ref == 'refs/heads/main' && {self.caller}\n", build)
        self.assertIn(f"if: ${{{{ !inputs.dry_run && github.ref == 'refs/heads/main' && {self.caller} }}}}\n", publish)
        self.assertEqual(len(re.findall(r"dry_run:\n(?: +(?:description|type): .*\n)+ +default: true\n", self.release)), 2)

    def test_only_publish_has_secrets_and_the_release_environment(self):
        build, publish = job(self.release, "build"), job(self.release, "publish")
        self.assertEqual(self.release.count("secrets."), publish.count("secrets."))
        self.assertIn("    environment: release\n", publish)
        self.assertIn("    needs: build\n", publish)
        self.assertNotIn("write", build)
        self.assertIn("if ($code -eq 0) { throw", publish)
        self.assertIn("if ($out -notmatch 'HTTP 404') { throw", publish)
        self.assertLess(publish.index("if ($draft -and $draft -ne $env:GITHUB_SHA) { throw"), publish.index("release\\github_release.py"))

    def test_auto_publish_needs_the_switch_and_a_green_two_parent_promotion(self):
        detect, call = job(self.auto, "detect"), job(self.auto, "release")
        self.assertIn("on:\n  push:\n    branches: [main]\n", self.auto)
        self.assertIn("(vars.AUTO_PUBLISH == '1' || vars.AUTO_PUBLISH == 'dry-run')", detect)
        self.assertIn("dry_run: ${{ vars.AUTO_PUBLISH != '1' }}", call)
        self.assertIn("if: needs.detect.outputs.release == 'true'", call)
        self.assertNotIn("write", detect)
        self.assertEqual(detect.count("release=true"), 1)
        for guard in ("wc -w)\" -ne 3", "--detect HEAD^1) || fail", "HEAD^2^{tree}')\" ] || fail", "app_id=15368",
                      '[ "$ok" = true ] || fail'):
            self.assertLess(detect.index(guard), detect.index("release=true"))
        checks = re.search(r"for check in (.+); do", detect)[1].split()
        ci = (WORKFLOWS / "tests.yml").read_text("utf-8")
        for check in checks:
            job(ci, check)  # each check release-auto waits for is a job of tests.yml


if __name__ == "__main__":
    unittest.main()
