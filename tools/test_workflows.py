"""What the workflows and the scripts that mirror them promise, read from the files themselves.

Nothing here runs a workflow: each of these was a thing that went wrong without a job turning red.

    python3 -m unittest discover -s tools -p 'test_*.py'
"""

import pathlib
import re
import subprocess
import unittest

import yaml

ROOT = pathlib.Path(__file__).resolve().parent.parent
WORKFLOWS = ROOT / ".github" / "workflows"
ACTIONS = ROOT / ".github" / "actions"
SHA = re.compile(r"[0-9a-f]{40}")


def every_file():
    return sorted(WORKFLOWS.glob("*.yml")) + sorted(ACTIONS.glob("*/action.yml"))


def uses_in(node):
    """Every `uses:` value in a parsed workflow or action, wherever it is nested."""
    if isinstance(node, dict):
        for key, value in node.items():
            if key == "uses" and isinstance(value, str):
                yield value
            else:
                yield from uses_in(value)
    elif isinstance(node, list):
        for item in node:
            yield from uses_in(item)


class PinsEveryAction(unittest.TestCase):
    def test_no_action_from_outside_is_named_by_a_tag_or_a_branch(self):
        # A tag is moved by whoever owns the repository: `@master` and `@v7` were whatever they
        # were that day, in the job that holds the key every update of the phone application is
        # checked against. Pinned to a commit, and the dependabot file proposes the next one.
        loose = []
        for path in every_file():
            for used in uses_in(yaml.safe_load(path.read_text(encoding="utf-8"))):
                if used.startswith("./"):
                    continue
                _, _, ref = used.partition("@")
                if not SHA.fullmatch(ref):
                    loose.append(f"{path.name}: {used}")
        self.assertEqual(loose, [])

    def test_the_files_were_found(self):
        # A rename of the folder would make the test above read nothing and pass.
        self.assertGreaterEqual(len(every_file()), 4)
        self.assertGreater(sum(1 for p in every_file() for _ in uses_in(yaml.safe_load(p.read_text()))), 20)

    def test_dependabot_is_told_to_advance_them(self):
        updates = yaml.safe_load((ROOT / ".github" / "dependabot.yml").read_text(encoding="utf-8"))["updates"]
        self.assertIn("github-actions", {u["package-ecosystem"] for u in updates})


class ChecksWhatItDoesNotTrust(unittest.TestCase):
    def test_the_release_checks_every_downloaded_file_against_the_sums(self):
        # `--ignore-missing` only verified the files the list named: one it did not name went out
        # in the signed repositories unchecked.
        release = (WORKFLOWS / "release.yml").read_text(encoding="utf-8")
        self.assertNotIn("sha256sum --check --ignore-missing", release)
        self.assertEqual(release.count("tools/check_sums.sh"), 2)

    def test_the_android_job_builds_the_minified_release_on_every_run(self):
        # R8 was first run at the tag, with the key in the environment.
        ci = yaml.safe_load((WORKFLOWS / "ci.yml").read_text(encoding="utf-8"))
        runs = [step.get("run", "") for step in ci["jobs"]["android"]["steps"]
                if "if" not in step and "gradlew" in step.get("run", "")]
        self.assertTrue(any("assembleRelease" in run for run in runs), runs)

    def test_the_signed_apk_is_compared_with_the_key_of_the_last_release(self):
        ci = (WORKFLOWS / "ci.yml").read_text(encoding="utf-8")
        self.assertIn("signed with another key than the latest release", ci)

    def test_the_server_is_built_with_the_oldest_rust_it_claims(self):
        ci = yaml.safe_load((WORKFLOWS / "ci.yml").read_text(encoding="utf-8"))
        text = " ".join(step.get("run", "") for step in ci["jobs"]["server-msrv"]["steps"])
        self.assertIn("rust-version", text)
        self.assertIn("cargo \"+$msrv\" check --locked", text)

    def test_every_job_a_job_waits_for_exists(self):
        for path in WORKFLOWS.glob("*.yml"):
            jobs = yaml.safe_load(path.read_text(encoding="utf-8"))["jobs"]
            for name, job in jobs.items():
                needs = job.get("needs", [])
                for needed in [needs] if isinstance(needs, str) else needs:
                    self.assertIn(needed, jobs, f"{path.name}: {name} waits for {needed}")

    def test_the_sonar_job_waits_for_each_job_whose_report_it_reads(self):
        ci = yaml.safe_load((WORKFLOWS / "ci.yml").read_text(encoding="utf-8"))
        reports = {
            step["with"]["name"]: name
            for name, job in ci["jobs"].items() for step in job.get("steps", [])
            if str(step.get("uses", "")).startswith("actions/upload-artifact@")
            and str(step.get("with", {}).get("name", "")).startswith("coverage-")
        }
        self.assertEqual(set(reports), {"coverage-python", "coverage-rust", "coverage-cpp", "coverage-android"})
        self.assertLessEqual(set(reports.values()), set(ci["jobs"]["sonar"]["needs"]))

    def test_the_windows_job_fails_on_a_library_the_program_asks_for_and_the_folder_lacks(self):
        windows = (WORKFLOWS / "windows.yml").read_text(encoding="utf-8")
        self.assertIn('if [ -n "$missing" ]; then echo "missing: $missing"; exit 1; fi', windows)


class NeverHidesAFailureInAPipe(unittest.TestCase):
    def test_no_step_pipes_a_check_into_tee_without_pipefail(self):
        # `apksigner verify … | tee` was the exit status of `tee`: a signature that did not
        # verify went on to the next line. GitHub's default `bash -e` has no pipefail.
        for file in WORKFLOWS.glob("*.yml"):
            for line in file.read_text(encoding="utf-8").splitlines():
                if re.search(r"\|\s*tee\b", line):
                    self.assertIn("pipefail", file.read_text(encoding="utf-8"), f"{file.name}: {line.strip()}")


class UpdatesTheWindowsServerSettings(unittest.TestCase):
    def test_the_installer_adds_the_folders_an_older_settings_file_lacks_on_an_update(self):
        text = (ROOT / "server" / "windows" / "leaf-server.iss").read_text(encoding="utf-8")
        self.assertIn("procedure AddMissingFolders", text)
        self.assertRegex(text, r"else\s+AddMissingFolders;")
        # Naming the folder the server already used, beside the library, so nothing moves.
        self.assertIn("Beside + '\\personal'", text)
        self.assertIn("Beside + '\\sealed'", text)


class BuildsLikeTheCi(unittest.TestCase):
    """`tools/qt64.sh` rebuilt the client on Qt 6.4 from a list cut out of the action's YAML; the
    action began reading `client-build.txt` and the cut kept `$(grep ...)` as a package name."""

    def packages(self):
        out = subprocess.run([str(ROOT / "tools" / "qt64.sh"), "packages"], capture_output=True,
                             text=True, check=True).stdout
        return out.split()

    def test_the_image_installs_what_client_build_lists(self):
        listed = [line for line in (ROOT / "packaging/ubuntu/client-build.txt").read_text().splitlines()
                  if line and not line.startswith("#")]
        packages = self.packages()
        self.assertTrue(set(listed) <= set(packages), set(listed) - set(packages))
        self.assertIn("qt6-base-dev", packages)

    def test_no_package_name_is_shell_syntax(self):
        for name in self.packages():
            self.assertRegex(name, r"^[a-z0-9][a-z0-9+.\-]*$")

    def test_it_adds_what_a_runner_has_and_a_bare_image_does_not(self):
        self.assertTrue({"ccache", "xauth", "xvfb"} <= set(self.packages()))


class SaysTheSameThingTwice(unittest.TestCase):
    """The Windows service and `install.sh` write the same settings file in two languages."""

    def test_the_windows_installer_keeps_the_service_folders_where_only_administrators_write(self):
        iss = (ROOT / "server" / "windows" / "leaf-server.iss").read_text(encoding="utf-8")
        for name in ("LEAF_PERSONAL", "LEAF_SEALED", "LEAF_INBOX", "LEAF_DROP", "LEAF_CACHE", "LEAF_DB"):
            self.assertRegex(iss, rf"'{name}=' \+ Quoted\(Data \+", name)
        # The default library is under the same folder, not in the public documents.
        self.assertNotIn("commondocs", iss.split("[Code]", 1)[1])

    def test_the_linux_installer_writes_the_same_folders_the_windows_one_does(self):
        iss = (ROOT / "server" / "windows" / "leaf-server.iss").read_text(encoding="utf-8")
        install = (ROOT / "install.sh").read_text(encoding="utf-8")
        shared = set(re.findall(r"'(LEAF_[A-Z_]+)='", iss)) & set(re.findall(r"printf '(LEAF_[A-Z_]+)=", install))
        self.assertTrue({"LEAF_LIBRARY", "LEAF_INBOX", "LEAF_DROP", "LEAF_PERSONAL", "LEAF_SEALED"} <= shared, shared)

    def test_every_variable_the_installer_writes_is_documented(self):
        documented = (ROOT / "docs" / "server.md").read_text(encoding="utf-8")
        install = (ROOT / "install.sh").read_text(encoding="utf-8")
        for name in set(re.findall(r"printf '(LEAF_[A-Z_]+)=", install)):
            # `LEAF_TLS_CERT · _KEY · _HOSTS` is one row: the later names are written by their ending.
            ending = "_" + name.rsplit("_", 1)[1] if name.startswith("LEAF_TLS_") else name
            self.assertTrue(f"`{name}`" in documented or f"`{ending}`" in documented, name)


if __name__ == "__main__":
    unittest.main()
