"""sonar_gate.py: which commits may be released, on answers made up here."""

import pathlib
import tempfile
import unittest

import sonar_gate

RELEASED = "eee1378d2edb61acbeebae4bee386b22df434126"


def branch(name, sha, status="OK"):
    return {"name": name, "commit": {"sha": sha}, "status": {"qualityGateStatus": status}}


class PassesOnlyWhatWasAnalysedAndPassed(unittest.TestCase):
    def test_the_head_of_develop_passed(self):
        said = sonar_gate.verdict([branch("main", "0" * 40), branch("develop", RELEASED)], RELEASED)
        self.assertEqual(said, "SonarCloud passed eee1378d on develop")

    def test_a_hotfix_is_found_on_main(self):
        said = sonar_gate.verdict([branch("main", RELEASED), branch("develop", "1" * 40)], RELEASED)
        self.assertIn("on main", said)

    def test_a_gate_that_failed_is_refused(self):
        with self.assertRaises(SystemExit) as refused:
            sonar_gate.verdict([branch("develop", RELEASED, "ERROR")], RELEASED)
        self.assertIn("is ERROR", str(refused.exception))

    def test_a_gate_not_computed_is_refused(self):
        unrated = {"name": "develop", "commit": {"sha": RELEASED}, "status": {}}
        with self.assertRaises(SystemExit) as refused:
            sonar_gate.verdict([unrated], RELEASED)
        self.assertIn("not computed", str(refused.exception))

    def test_a_commit_not_analysed_yet_is_refused(self):
        with self.assertRaises(SystemExit) as refused:
            sonar_gate.verdict([branch("develop", "1" * 40)], RELEASED)
        self.assertIn("has not analysed eee1378d", str(refused.exception))
        self.assertIn("develop at 11111111", str(refused.exception))


class ReadsTheProject(unittest.TestCase):
    def test_the_key_is_read_from_the_properties(self):
        with tempfile.TemporaryDirectory() as folder:
            pathlib.Path(folder, "sonar-project.properties").write_text(
                "# comment\nsonar.organization=o\nsonar.projectKey = Owner_Leaf\n")
            self.assertEqual(sonar_gate.project_key(pathlib.Path(folder)), "Owner_Leaf")

    def test_properties_without_a_key_are_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            pathlib.Path(folder, "sonar-project.properties").write_text("sonar.organization=o\n")
            with self.assertRaises(SystemExit):
                sonar_gate.project_key(pathlib.Path(folder))

    def test_the_repository_names_its_project(self):
        self.assertEqual(sonar_gate.project_key(), "Pierrickbrd_Leaf")


if __name__ == "__main__":
    unittest.main()
