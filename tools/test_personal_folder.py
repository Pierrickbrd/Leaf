"""The step the packages run on install and on upgrade, to make the folder the sealed personal
libraries are kept in.

`install.sh` makes it since 1.0.1, but an installation made before it is brought up to date with
apt or dnf, which never run `install.sh` again: without this step, every personal library of such
an installation was refused with a 500. The snippet is sourced here and `install` only prints
what it would have done, since nothing runs as root.

    python3 -m unittest discover -s tools -p 'test_*.py'
"""

import getpass
import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
SNIPPET = ROOT / "packaging" / "personal-folder.sh"


def stubs(owner="0"):
    """Nothing runs as root here: what would be made is printed, and the parent is said to be
    owned by `owner` (root's, unless a case says otherwise)."""
    return (
        # The mode is printed with the path, not dropped: a stub that swallowed `-m 0700` left this
        # suite green when the option was taken out of the script, and the folder of sealed files
        # was then made readable by whoever the umask allowed.
        'mkdir() { mode=; [ "$1" = -m ] && { mode=" -m $2"; shift 2; }; shift; echo "mkdir$mode $*"; }\n'
        'chown() { echo "chown $*"; }\n'
        f'held_by_alone() {{ [ "$2" = root ] && [ {owner} = 0 ]; }}\n'
        f"systemctl() {{ echo '{getpass.getuser()}'; }}\n"
    )


def made(environment_file, extra="", owner="0"):
    """What the step would run, given an environment file's text (or none)."""
    with tempfile.TemporaryDirectory() as folder:
        path = pathlib.Path(folder, "server.env")
        if environment_file is not None:
            path.write_text(environment_file.replace("@", folder))
        script = f"""
            . '{SNIPPET}'
            {stubs(owner)}
            LEAF_ENV_FILE='{path}'
            {extra}
            make_personal_folder
        """
        result = subprocess.run(["sh", "-c", script], capture_output=True, text=True)
        return result, folder


class MakesThePersonalFolderOnUpgrade(unittest.TestCase):
    def test_it_is_made_beside_the_library_closed_to_everybody_but_the_service(self):
        user = getpass.getuser()
        group = subprocess.run(["id", "-gn"], capture_output=True, text=True).stdout.strip()
        result, folder = made('LEAF_LIBRARY="@/library"\nLEAF_PORT=8081\n')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(
            result.stdout.splitlines(),
            [f"mkdir -m 0700 {folder}/personal", f"chown -h {user}:{group} {folder}/personal"],
        )

    def test_an_unquoted_library_is_read_too(self):
        result, folder = made("LEAF_LIBRARY=@/library\n")
        self.assertIn(f"{folder}/personal", result.stdout)

    def test_a_folder_somebody_chose_is_not_ours_to_make(self):
        result, _ = made('LEAF_LIBRARY="@/library"\nLEAF_PERSONAL="@/elsewhere"\n')
        self.assertEqual(result.stdout, "")

    def test_an_existing_folder_is_left_as_it_is(self):
        with tempfile.TemporaryDirectory() as folder:
            pathlib.Path(folder, "personal").mkdir()
            path = pathlib.Path(folder, "server.env")
            path.write_text(f'LEAF_LIBRARY="{folder}/library"\n')
            result = subprocess.run(
                ["sh", "-c", f". '{SNIPPET}'; {stubs()} "
                             f"LEAF_ENV_FILE='{path}'; make_personal_folder"],
                capture_output=True, text=True)
        self.assertEqual(result.stdout, "")

    def test_a_link_in_its_place_is_left_alone(self):
        with tempfile.TemporaryDirectory() as folder:
            pathlib.Path(folder, "personal").symlink_to(pathlib.Path(folder, "elsewhere"))
            path = pathlib.Path(folder, "server.env")
            path.write_text(f'LEAF_LIBRARY="{folder}/library"\n')
            result = subprocess.run(
                ["sh", "-c", f". '{SNIPPET}'; {stubs()} "
                             f"LEAF_ENV_FILE='{path}'; make_personal_folder"],
                capture_output=True, text=True)
        self.assertEqual(result.stdout, "")

    def test_a_parent_that_is_not_roots_is_left_alone(self):
        # The service could make the folder there by itself, and root must not act in a folder
        # the service can put a link in.
        result, _ = made('LEAF_LIBRARY="@/library"\n', owner="1000")
        self.assertEqual((result.returncode, result.stdout), (0, ""))

    def test_a_parent_is_held_alone_only_when_nobody_else_can_write_in_it(self):
        # The real check, on real folders, for the account running the tests.
        me = getpass.getuser()
        with tempfile.TemporaryDirectory() as folder:
            parent = pathlib.Path(folder, "base")
            parent.mkdir()

            def held(name_of_owner):
                return subprocess.run(
                    ["sh", "-c", f". '{SNIPPET}'; held_by_alone '{parent}' {name_of_owner}"],
                ).returncode == 0

            parent.chmod(0o755)
            self.assertTrue(held(me))
            # Another account than the one running this: `root` is the one to name, unless this
            # runs as root (a container's default), which owns the folder it just made.
            other = "root" if me != "root" else "nobody"
            self.assertFalse(held(other), "somebody else's folder")
            for mode in (0o775, 0o757, 0o777):
                parent.chmod(mode)
                self.assertFalse(held(me), oct(mode))

    def test_nothing_is_made_without_an_installation_to_read(self):
        result, _ = made(None)
        self.assertEqual((result.returncode, result.stdout), (0, ""))

    def test_a_library_at_the_root_has_no_folder_to_make_beside_it(self):
        result, _ = made('LEAF_LIBRARY="/library"\n')
        self.assertEqual((result.returncode, result.stdout), (0, ""))

    def test_a_path_written_with_an_escape_is_left_to_the_installer(self):
        result, _ = made('LEAF_LIBRARY="@/a\\"b/library"\n')
        self.assertEqual((result.returncode, result.stdout), (0, ""))

    def test_a_folder_the_machine_does_not_have_is_not_made(self):
        result, _ = made('LEAF_LIBRARY="/no/such/parent/library"\n')
        self.assertEqual((result.returncode, result.stdout), (0, ""))

    def test_the_snippet_has_no_percent_sign_a_spec_file_would_read_as_a_macro(self):
        self.assertNotIn("%", SNIPPET.read_text())


class TheDebianPackageRunsIt(unittest.TestCase):
    def test_its_postinst_makes_the_folder_before_restarting_the_service(self):
        script = (ROOT / "tools" / "build_debs.sh").read_text()
        self.assertIn('cat "$root/packaging/personal-folder.sh"', script)
        self.assertLess(script.index("make_personal_folder"), script.index("try-restart"))


if __name__ == "__main__":
    unittest.main()
