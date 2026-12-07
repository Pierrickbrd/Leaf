"""The apt repository the releases publish, built with a key made for the test and read back
the way apt reads it: the signature first, then the lists it signs.

    python3 -m unittest discover -s tools -p 'test_*.py'

The rpm and Flatpak halves need createrepo_c, rpmsign and flatpak, which the release's runner
installs; they are exercised there, where a missing tool fails the release rather than a test.
"""

import gzip
import hashlib
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "tools" / "publish_repos.sh"

# What building an apt repository needs of the machine. Skipped, with the tool named, where one is
# missing: a developer's Fedora has none of them, and a test that crashed in setUp read as a
# fault of the script. CI installs `apt-utils`, and a skip there would be a decision somebody read.
APT_TOOLS = ("dpkg-deb", "gpg", "gpgv", "apt-ftparchive")
MISSING = [tool for tool in APT_TOOLS if shutil.which(tool) is None]


def a_package(folder, name, version, arch):
    """A real .deb of `arch` that holds nothing, so that apt-ftparchive reads its fields."""
    stage = pathlib.Path(folder, f".stage-{name}-{arch}")
    (stage / "DEBIAN").mkdir(parents=True)
    (stage / "DEBIAN" / "control").write_text(
        f"Package: {name}\nVersion: {version}\nArchitecture: {arch}\n"
        "Maintainer: Test <test@example.invalid>\nDescription: test\n")
    subprocess.run(["dpkg-deb", "--root-owner-group", "--build", str(stage),
                    str(pathlib.Path(folder, f"{name}_{version}_{arch}.deb"))],
                   check=True, capture_output=True)
    shutil.rmtree(stage)


@unittest.skipIf(MISSING, f"needs {', '.join(MISSING)}")
class PublishesTheAptRepository(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        work = pathlib.Path(self.folder.name)
        self.gnupg = work / "gnupg"
        self.gnupg.mkdir(mode=0o700)
        self.env = dict(os.environ, GNUPGHOME=str(self.gnupg))
        subprocess.run(
            ["gpg", "--batch", "--passphrase", "", "--quick-gen-key",
             "Leaf test <test@example.invalid>", "ed25519", "sign", "never"],
            env=self.env, check=True, capture_output=True)
        listed = subprocess.run(["gpg", "--batch", "--with-colons", "--list-keys"],
                                env=self.env, check=True, capture_output=True, text=True)
        self.key = next(line.split(":")[9] for line in listed.stdout.splitlines()
                        if line.startswith("fpr:"))
        self.packages = work / "packages"
        self.packages.mkdir()
        self.site = work / "site"

    def publish(self, *versions, keep="3"):
        for each in self.packages.iterdir():
            each.unlink()
        for version in versions:
            for arch in ("amd64", "arm64"):
                a_package(self.packages, "leaf-server", version, arch)
        return subprocess.run(
            [str(SCRIPT), str(self.site), str(self.packages)],
            env=dict(self.env, LEAF_GPG_KEY=self.key, LEAF_KEEP=keep),
            check=True, capture_output=True, text=True)

    def test_the_release_file_is_signed_by_the_key_published_beside_it(self):
        self.publish("1.0.0")
        keyring = pathlib.Path(self.folder.name, "leaf.gpg")
        subprocess.run(["gpg", "--batch", "--dearmor", "-o", str(keyring),
                        str(self.site / "leaf.asc")], env=self.env, check=True)
        dists = self.site / "apt" / "dists" / "stable"
        for checked in (["gpgv", "--keyring", str(keyring), str(dists / "InRelease")],
                        ["gpgv", "--keyring", str(keyring), str(dists / "Release.gpg"),
                         str(dists / "Release")]):
            subprocess.run(checked, check=True, capture_output=True)

    def test_the_lists_the_release_names_are_the_ones_beside_it(self):
        self.publish("1.0.0")
        dists = self.site / "apt" / "dists" / "stable"
        release = (dists / "Release").read_text()
        self.assertIn("Architectures: amd64 arm64", release)
        for arch in ("amd64", "arm64"):
            listed = dists / "main" / f"binary-{arch}" / "Packages"
            digest = hashlib.sha256(listed.read_bytes()).hexdigest()
            self.assertIn(f"{digest} ", release, arch)
            self.assertEqual(listed.read_bytes(),
                             gzip.decompress((dists / "main" / f"binary-{arch}" / "Packages.gz").read_bytes()))
            # Each architecture lists its own package, and only it.
            self.assertIn(f"Filename: pool/leaf-server_1.0.0_{arch}.deb", listed.read_text())
            self.assertEqual(1, listed.read_text().count("Package: leaf-server"), arch)

    def test_only_the_last_versions_are_kept_and_1_0_10_is_later_than_1_0_9(self):
        self.publish("1.0.8", "1.0.9")
        self.publish("1.0.10", keep="2")
        kept = sorted(p.name for p in (self.site / "apt" / "pool").iterdir())
        self.assertEqual(["leaf-server_1.0.10_amd64.deb", "leaf-server_1.0.10_arm64.deb",
                          "leaf-server_1.0.9_amd64.deb", "leaf-server_1.0.9_arm64.deb"], kept)
        listed = (self.site / "apt" / "dists" / "stable" / "main" / "binary-amd64" / "Packages").read_text()
        self.assertNotIn("1.0.8", listed)

    def test_pages_is_told_not_to_run_jekyll(self):
        self.publish("1.0.0")
        self.assertTrue((self.site / ".nojekyll").exists())


@unittest.skipIf(shutil.which("gpg") is None, "needs gpg")
class PublishesTheFlatpakRepositoryRestoredFromPages(unittest.TestCase):
    """The repository is rebuilt from the Pages branch, where git has dropped every empty
    folder. flatpak and ostree are replaced by stubs that behave as the real ones did on the
    release of 1.0.1: `build-update-repo` fails on a repository with no `refs/remotes`."""

    def test_the_folders_git_does_not_keep_are_made_again_before_the_repository_is_updated(self):
        with tempfile.TemporaryDirectory() as folder:
            work = pathlib.Path(folder)
            tools = work / "bin"
            tools.mkdir()
            log = work / "calls.log"
            for name, body in {
                # Every call is written down, so that what the script did is read and not only
                # that it ended well: a script that skipped the import and the update exits 0 too.
                "flatpak": f'echo "flatpak $*" >> "{log}"\n'
                           'case "$1" in\n'
                           '  build-update-repo) for d in refs/remotes tmp state; do\n'
                           '    [ -d "${@: -1}/$d" ] || { echo "error: opendir($d)" >&2; exit 1; }\n'
                           '  done ;;\nesac\n',
                "ostree": f'echo "ostree $*" >> "{log}"\n',
            }.items():
                (tools / name).write_text("#!/bin/bash\n" + body)
                (tools / name).chmod(0o755)
            site = work / "site"
            (site / "flatpak" / "repo" / "refs" / "heads").mkdir(parents=True)
            (site / "flatpak" / "repo" / "config").write_text("[core]\n")
            packages = work / "packages"
            packages.mkdir()
            (packages / "leaf-1.0.1-x86_64.flatpak").write_text("")
            gnupg = work / "gnupg"
            gnupg.mkdir(mode=0o700)
            env = dict(os.environ, GNUPGHOME=str(gnupg), PATH=f"{tools}:{os.environ['PATH']}")
            subprocess.run(["gpg", "--batch", "--passphrase", "", "--quick-gen-key",
                            "Leaf test <test@example.invalid>", "ed25519", "sign", "never"],
                           env=env, check=True, capture_output=True)
            listed = subprocess.run(["gpg", "--batch", "--with-colons", "--list-keys"], env=env,
                                    check=True, capture_output=True, text=True)
            key = next(line.split(":")[9] for line in listed.stdout.splitlines()
                       if line.startswith("fpr:"))
            result = subprocess.run([str(SCRIPT), str(site), str(packages)],
                                    env=dict(env, LEAF_GPG_KEY=key), capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            calls = log.read_text().splitlines()
            repo = site / "flatpak" / "repo"
            # The bundle was imported into the repository, then the repository was updated, in that order.
            imported = next(i for i, c in enumerate(calls) if c.startswith("flatpak build-import-bundle"))
            updated = next(i for i, c in enumerate(calls) if c.startswith("flatpak build-update-repo"))
            self.assertLess(imported, updated)
            self.assertIn(str(repo), calls[imported])
            self.assertIn("leaf-1.0.1-x86_64.flatpak", calls[imported])
            # The folders git drops were made again, and the files clients read were written.
            for folder_made in ("refs/remotes", "tmp", "state", "extensions"):
                self.assertTrue((repo / folder_made).is_dir(), folder_made)
            self.assertIn("Url=", (site / "flatpak" / "leaf.flatpakrepo").read_text())
            self.assertTrue(list((site / "flatpak").glob("*.flatpakref")))


if __name__ == "__main__":
    unittest.main()
