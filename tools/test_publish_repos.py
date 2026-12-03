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


if __name__ == "__main__":
    unittest.main()
