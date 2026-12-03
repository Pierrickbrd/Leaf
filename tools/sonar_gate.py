#!/usr/bin/env python3
"""Refuses to release a commit SonarCloud has not passed.

1.0.0 was tagged on a commit whose quality gate nobody had seen: the analysis ran on each pull
request, which only grades the code it changes, and on `main` once the release had been
published. Three findings that no pull request had brought were the first thing `main` showed
after it.

A release is cut from the head of `develop`, or from `main` for a hotfix, and both are analysed
on every push. This asks SonarCloud for the branch whose last analysis is the commit being
released, and refuses one that has none, or whose quality gate did not pass.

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
    """What SonarCloud said of `commit`, as a sentence; raises when it is not a pass."""
    for branch in analysed:
        if (branch.get("commit") or {}).get("sha") != commit:
            continue
        status = (branch.get("status") or {}).get("qualityGateStatus")
        if status != "OK":
            raise SystemExit(f"SonarCloud: the quality gate of {branch['name']} at {commit[:8]} "
                             f"is {status or 'not computed'}")
        return f"SonarCloud passed {commit[:8]} on {branch['name']}"
    last = ", ".join(f"{b['name']} at {(b.get('commit') or {}).get('sha', '?')[:8]}" for b in analysed)
    raise SystemExit(f"SonarCloud has not analysed {commit[:8]} on any branch (last: {last}); "
                     "wait for the ci run of that push to end")


def main(argv):
    if len(argv) != 2:
        raise SystemExit("usage: tools/sonar_gate.py <commit>")
    return verdict(branches(project_key(), os.environ.get("SONAR_TOKEN", "")), argv[1])


if __name__ == "__main__":
    print(main(sys.argv))
