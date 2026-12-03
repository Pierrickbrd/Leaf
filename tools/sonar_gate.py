#!/usr/bin/env python3
"""Refuses to release a commit SonarCloud has not passed.

1.0.0 was tagged on a commit whose quality gate nobody had seen: the analysis ran on each pull
request, which only grades the code it changes, and on `main` once the release had been
published. Three findings that no pull request had brought were the first thing `main` showed
after it.

Only the main branch can be asked: SonarCloud's free plan analyses `develop` and shows nothing
of it. So `main` is moved forward to the commit before it is tagged, and `ci` analyses it. This
refuses a commit that analysis has not reached yet, or whose quality gate did not pass.

    python3 tools/sonar_gate.py <commit>

Reads the project from sonar-project.properties and the token from SONAR_TOKEN.
"""

import base64
import json
import os
import pathlib
import sys
import urllib.parse
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
SERVER = "https://sonarcloud.io"


def project_key(root=ROOT):
    for line in (root / "sonar-project.properties").read_text(encoding="utf-8").splitlines():
        name, _, value = line.partition("=")
        if name.strip() == "sonar.projectKey" and value.strip():
            return value.strip()
    raise SystemExit("sonar-project.properties names no sonar.projectKey")


def branches(key, token):
    query = urllib.parse.urlencode({"project": key})
    request = urllib.request.Request(f"{SERVER}/api/project_branches/list?{query}")
    if token:
        credentials = base64.b64encode(f"{token}:".encode()).decode()
        request.add_header("Authorization", f"Basic {credentials}")
    with urllib.request.urlopen(request, timeout=30) as answer:
        return json.load(answer)["branches"]


def verdict(analysed, commit):
    """What SonarCloud said of `commit` on the main branch, as a sentence; raises when it is
    not a pass."""
    main = next((branch for branch in analysed if branch.get("isMain")), None)
    if main is None:
        raise SystemExit("SonarCloud lists no main branch for the project")
    last = (main.get("commit") or {}).get("sha", "")
    if last != commit:
        raise SystemExit(f"SonarCloud last analysed {main['name']} at {last[:8] or 'nothing'}, not "
                         f"{commit[:8]}; move {main['name']} to it and wait for its ci run to end")
    status = (main.get("status") or {}).get("qualityGateStatus")
    if status != "OK":
        raise SystemExit(f"SonarCloud: the quality gate of {main['name']} at {commit[:8]} "
                         f"is {status or 'not computed'}")
    return f"SonarCloud passed {commit[:8]} on {main['name']}"


def main(argv):
    if len(argv) != 2:
        raise SystemExit("usage: tools/sonar_gate.py <commit>")
    return verdict(branches(project_key(), os.environ.get("SONAR_TOKEN", "")), argv[1])


if __name__ == "__main__":
    print(main(sys.argv))
