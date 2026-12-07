#!/usr/bin/env python3
"""Checks a running server against contract/openapi.yaml.

The contract is what both clients will be generated from, so a divergence between it and
the server is not a documentation problem — it is a client that will not compile, or worse,
one that compiles and reads a field that is never sent.

Hand-written assertions cannot cover every operation of the contract and its schemas. This can:
every response is validated against the schema the contract declares for the status it
came back with, so a renamed field, a number spelled as text or a missing required key is
caught the moment it happens.

It says at the end how many operations it drove and which it did not. An operation that is
neither driven nor listed in `NOT_DRIVEN`, with the reason, fails the run: a route added to the
contract and never called here was a schema nobody checked, and the run said it conformed.

    tools/conformance.py [base-url] [key] [certificate-fingerprint] [--allow-writes-on-real-server]

It WRITES: it renames and deletes on the library it is given, empties the cache, starts a scan
and links and unlinks devices. Run it against a copy (`tools/fixture.py`), never a library that
matters. For that reason it refuses a server that is not on this machine (127.0.0.0/8, `::1`,
`localhost`) unless `--allow-writes-on-real-server` is given: a base URL typed from a shell
history was the whole distance between a conformance run and somebody's reading positions.

Over https the server holds a certificate it signed itself, which is the arrangement the
clients use: they trust the fingerprint the server prints at startup rather than a public
authority. Give that fingerprint as the third argument and this speaks to it the same way —
which also makes it the only thing that checks the pinning story works at all.

Reports every mismatch it finds, then exits non-zero, so CI can hold the line.
"""

import hashlib
import ipaddress
import json
import ssl
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

import yaml
from jsonschema import Draft202012Validator

DEFAULT_BASE = "http://127.0.0.1:8477"

# The templates the contract names, written once: each is the second half of a `check` that says
# which operation a call was, and a typo in one of two copies is a call that matches nothing.
SERIES_COVER = "/series/{id}/cover"
ENTRY_COVER = "/entries/{id}/cover"
ENTRY_PAGE = "/entries/{id}/pages/{number}"
SCAN = "/scan"
DROP = "/drop"
LINK_CODE = "/link/codes/{id}"
DEVICE = "/device"
# Beside this file and not beside the shell: the tests of `tools/` run from the root in CI and from
# `tools/` by hand, and the same path was found by the first only.
CONTRACT = str(Path(__file__).resolve().parent.parent / "contract" / "openapi.yaml")

# The contract's own path templates. They are the keys the schemas are looked up under, so
# they have to read exactly as `openapi.yaml` spells them — naming them once means a rename
# in the contract is a rename here, and not four of them.
SERIES = "/series"
ONE_SERIES = "/series/{id}"
ONE_ENTRY = "/entries/{id}"
ENTRY_PROGRESS = "/entries/{id}/progress"
SERIES_PROGRESS = "/series/{id}/progress"
READING_DIRECTION = "/series/{id}/reading-direction"
UP_NEXT = "/next"
CHANGES = "/changes"
IMPORT = "/import"
ONE_IMPORT = "/import/{id}"
PROFILES = "/profiles"
ONE_PROFILE = "/profiles/{id}"
READING = "/profile/reading"
ONE_DEVICE = "/devices/{id}"
LIBRARIES = "/libraries"
PERSONAL = "/libraries/personal"
ONE_PERSONAL = "/libraries/personal/{profileId}"


def trust(base, pin):
    """How to trust a server that signed its own certificate, or nothing over plain http.

    The pinned certificate becomes the only authority there is: Python verifies against it,
    and against nothing else. Which certificate that is was settled by the fingerprint — so
    the check is not skipped, its trust anchor is simply this one server rather than a public
    root store. Hostname verification stays on: the certificate carries the host it was
    generated for as a subject alternative name.
    """
    if not base.startswith("https://"):
        return None
    host, _, port = base[len("https://"):].partition(":")
    offered = ssl.get_server_certificate((host, int(port or 443)))
    digest = hashlib.sha256(ssl.PEM_cert_to_DER_cert(offered)).hexdigest()
    if not pin:
        raise ValueError("this server signs its own certificate: pass its fingerprint as "
                         f"the third argument.\n  it is offering {digest}")
    if digest != pin:
        raise ValueError("the certificate offered is not the one pinned"
                         f"\n  offered {digest}\n  pinned  {pin}")
    print(f"certificate pinned: {digest[:16]}…")
    context = ssl.create_default_context(cadata=offered)
    # Written down rather than inherited. Python's defaults are already this on any version
    # this script would run on, but a floor that depends on the interpreter is a floor
    # nobody can read from here — and the server speaks 1.2 and 1.3, nothing older.
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    return context


class Server:
    """The server under test: where it is, the key to reach it, and how to trust it."""

    def __init__(self, base, key="", context=None):
        self.base = base
        self.key = key
        self.context = context
        # The kind of body of the last answer, which the contract declares for what is not JSON.
        self.last_type = ""

    def call(self, path, method="GET", body=None, headers=None):
        sent = {"X-Leaf-Key": self.key} if self.key else {}
        sent.update(headers or {})
        data = None
        if isinstance(body, bytes):
            # A file or an image, with the type the caller names: what the contract declares for it.
            data = body
            sent.setdefault("Content-Type", "application/octet-stream")
        elif body is not None:
            data = json.dumps(body).encode()
            sent["Content-Type"] = "application/json"
        request = urllib.request.Request(self.base + path, data=data, headers=sent, method=method)
        try:
            with urllib.request.urlopen(request, context=self.context) as response:
                self.last_type = (response.headers.get("Content-Type") or "").split(";")[0].strip()
                return response.status, self.body(response.read(), response.headers)
        except urllib.error.HTTPError as e:
            self.last_type = (e.headers.get("Content-Type") or "").split(";")[0].strip()
            return e.code, self.body(e.read(), e.headers)

    @staticmethod
    def body(raw, headers):
        """The JSON an answer carries; the bytes of one that is not JSON (an image, a volume),
        which the contract declares as such. Parsed by what the answer says it is, so that a
        server answering text where the contract promises JSON is a divergence and not a crash."""
        if not raw:
            return None
        if "json" in (headers.get("Content-Type") or ""):
            return json.loads(raw)
        return bytes(raw)


class Contract:
    """The contract, and the schema it declares for one answer."""

    def __init__(self, spec):
        self.spec = spec

    @classmethod
    def read(cls, path):
        with open(path, encoding="utf-8") as handle:
            return cls(yaml.safe_load(handle))

    def resolve(self, node, seen=()):
        """Follows $ref, and stops rather than looping on a schema that refers to itself."""
        if isinstance(node, dict):
            if "$ref" in node:
                key = node["$ref"]
                if key in seen:
                    return {}
                target = self.spec
                for part in key.lstrip("#/").split("/"):
                    target = target[part]
                return self.resolve(target, seen + (key,))
            return {k: self.resolve(v, seen) for k, v in node.items()}
        if isinstance(node, list):
            return [self.resolve(v, seen) for v in node]
        return node

    METHODS = ("get", "put", "post", "patch", "delete")

    def operations(self):
        """Every `(METHOD, template)` the contract declares."""
        return sorted(
            (method.upper(), template)
            for template, item in self.spec["paths"].items()
            for method in item
            if method in self.METHODS
        )

    def schema_for(self, template, method, status):
        operation = self.spec["paths"].get(template, {}).get(method.lower())
        if not operation:
            return None, f"the contract declares no {method} {template}"
        response = operation.get("responses", {}).get(str(status))
        if not response:
            return None, f"the contract declares no {status} for {method} {template}"
        content = self.resolve(response).get("content", {}).get("application/json")
        return (content["schema"] if content else None), None

    def media(self, template, method, status):
        """The kinds of body the contract says this answer carries: none, JSON, or what a file is."""
        operation = self.spec["paths"].get(template, {}).get(method.lower(), {})
        response = operation.get("responses", {}).get(str(status), {})
        return list(self.resolve(response).get("content", {}))


class Run:
    """One conformance run: every call it makes, and every divergence it found."""

    def __init__(self, server, contract):
        self.server = server
        self.contract = contract
        self.failures = []
        # Every `(METHOD, template)` this run called, so that the end can say which operations of
        # the contract it never drove: a check that covers half of them and says "conforms" is
        # the quieter way to be wrong.
        self.driven = set()
        # The status of the last answer, for the check that depends on how the one before went.
        self.last_status = None

    def fail(self, label, why):
        """A divergence that is not an answer: something the run needed and did not find."""
        self.failures.append(f"{label}: {why}")
        print(f"  ✗ {label:34} {why}")

    def check(self, label, path, template, method="GET", body=None, headers=None):
        status, payload = self.server.call(path, method, body, headers)
        self.last_status = status
        self.driven.add((method.upper(), template))
        schema, why = self.contract.schema_for(template, method, status)
        if why:
            self.failures.append(f"{label}: {status} — {why}")
            print(f"  ✗ {label:34} {status}  {why}")
            return payload
        if schema is None:
            # Declared without a body, and answered with one: the contract says nothing of what
            # was sent, which is a divergence and not a pass.
            declared = self.contract.media(template, method, status)
            if declared and payload is not None and self.server.last_type not in declared:
                self.failures.append(f"{label}: {status} — a {self.server.last_type or 'body without a type'}, "
                                     f"the contract declares {', '.join(declared)}")
                print(f"  ✗ {label:34} {status}  a {self.server.last_type}, the contract declares {', '.join(declared)}")
                return payload
            if payload not in (None, "", [], {}) and not declared:
                self.failures.append(f"{label}: {status} — the contract declares no body, the server sent one")
                print(f"  ✗ {label:34} {status}  the contract declares no body, the server sent one")
                return payload
            print(f"  · {label:34} {status}  " + (self.server.last_type if declared and payload is not None
                                              else "no body declared"))
            return payload
        errors = sorted(Draft202012Validator(schema).iter_errors(payload),
                        key=lambda e: list(e.path))
        if not errors:
            print(f"  ✓ {label:34} {status}")
            return payload
        for e in errors[:4]:
            where = "/".join(str(p) for p in e.absolute_path) or "(root)"
            self.failures.append(f"{label}: {where}: {e.message}")
            print(f"  ✗ {label:34} {status}  {where}: {e.message[:100]}")
        return payload


def reading(run):
    """Everything that only reads, and the two ids the rest of the run needs."""
    print("— reading —")
    run.check("health", "/health", "/health")
    page = run.check("series", SERIES, SERIES)
    # A library with nothing in it has no id to walk from: said, and not an IndexError.
    items = page.get("items") if isinstance(page, dict) else None
    if not items:
        run.fail("series", "the library holds no series: nothing to walk the routes from")
        return None, None
    series = items[0]["id"]
    run.check("filters", "/filters", "/filters")
    # An universe is walked through to its orders, because a route nobody walks is a route
    # whose schema nobody checks — and these two were written together.
    universes = run.check("universes", "/universes", "/universes")
    if universes:
        universe = universes[0]["id"]
        run.check(
            "universe orders",
            f"/universes/{universe}/orders",
            "/universes/{id}/orders",
        )
    run.check("format", "/format", "/format")
    run.check("one series", f"/series/{series}", ONE_SERIES)
    entries = run.check("series entries", f"/series/{series}/entries", "/series/{id}/entries")
    run.check("series chapters", f"/series/{series}/chapters", "/series/{id}/chapters")
    run.check("series arcs", f"/series/{series}/arcs", "/series/{id}/arcs")
    run.check("series folders", f"/series/{series}/folders", "/series/{id}/folders")
    run.check("series progress", f"/series/{series}/progress", SERIES_PROGRESS)
    run.check("unknown series", "/series/nope", ONE_SERIES)
    if not isinstance(entries, list) or not entries:
        run.fail("series entries", f"series {series} holds no entry: nothing to walk the routes from")
        return series, None
    entry = entries[0]["id"]
    run.check("one entry", f"/entries/{entry}", ONE_ENTRY)
    run.check("entry chapters", f"/entries/{entry}/chapters", "/entries/{id}/chapters")
    run.check("entry pages", f"/entries/{entry}/pages", "/entries/{id}/pages")
    run.check("unknown entry", "/entries/nope", ONE_ENTRY)
    # What is not JSON: the contract declares these answers by their status and their kind of
    # body, and a route nobody calls is a status nobody compares.
    run.check("series cover", f"/series/{series}/cover", SERIES_COVER)
    run.check("entry cover", f"/entries/{entry}/cover", ENTRY_COVER)
    run.check("one page", f"/entries/{entry}/pages/1", ENTRY_PAGE)
    run.check("page zero", f"/entries/{entry}/pages/0", ENTRY_PAGE)
    run.check("page of nothing", "/entries/nope/pages/1", ENTRY_PAGE)
    run.check("the volume's file", f"/entries/{entry}/file", "/entries/{id}/file")
    run.check("a file of the series", f"/series/{series}/files/0", "/series/{id}/files/{index}")
    run.check("export what is read", "/profile/export", "/profile/export")
    run.check("search", "/search?q=a", "/search")
    run.check("search by kind", "/search?q=a&kind=CHAPTER", "/search")
    run.check("up next", UP_NEXT, UP_NEXT)
    # Where things stand, and a token the server cannot know: both answer at once, so this never
    # waits the twenty-five seconds a real client would.
    run.check("changes", CHANGES, CHANGES)
    run.check("changes with a token of another time", f"{CHANGES}?since=old&wait=1", CHANGES)
    run.check("scan status", SCAN, SCAN)
    return series, entry


def progress(run, series, entry):
    print("— progress —")
    run.check("record", f"/entries/{entry}/progress", ENTRY_PROGRESS, "PATCH", {"page": 1})
    run.check("read back", f"/entries/{entry}/progress", ENTRY_PROGRESS)
    run.check("up next after", UP_NEXT, UP_NEXT)
    run.check("forget", f"/entries/{entry}/progress", ENTRY_PROGRESS, "DELETE")
    # The whole series at once. Driven here and not only in the server's own tests because
    # what this checks is the other thing: that the answer matches the schema the contract
    # publishes for it.
    whole = f"/series/{series}/progress"
    run.check("mark series read", whole, SERIES_PROGRESS, "PATCH", {"finished": True})
    run.check("mark series unread", whole, SERIES_PROGRESS, "PATCH", {"finished": False})
    run.check("unknown series", "/series/nope/progress", SERIES_PROGRESS, "PATCH",
              {"finished": True})
    run.check("forget the series", whole, SERIES_PROGRESS, "DELETE")


# `DELETE /series/{id}` and `DELETE /entries/{id}` are deliberately not driven here.
# This tool checks the *shape* of answers, and it can be pointed at a real server by hand —
# a shape check that unlinks files is a tool that can hurt the library it was aimed at. The
# two routes are covered by the server's own tests, against a library built for the purpose
# and thrown away after.
def records(run, series, entry):
    print("— records —")
    run.check("patch series", f"/series/{series}", ONE_SERIES, "PATCH", {"summary": "…"})
    run.check("patch unknown", "/series/nope", ONE_SERIES, "PATCH", {"summary": "…"})
    run.check("patch arcs", f"/series/{series}/arcs", "/series/{id}/arcs", "PATCH",
              [{"name": "Un cycle", "unit": "VOLUME", "from": 1, "to": 2}])
    run.check("patch entry", f"/entries/{entry}", ONE_ENTRY, "PATCH", {"title": "Un titre"})
    # The reader's own direction: its three answers, and the choice taken away at the end so
    # a run aimed at a real library leaves the series read the way its files say. The word
    # refused comes first — a 400 that answered 200 would have chosen it.
    chosen = f"/series/{series}/reading-direction"
    run.check("choose an unknown way", chosen, READING_DIRECTION, "PUT",
              {"readingDirection": "SIDEWAYS"})
    run.check("choose a way", chosen, READING_DIRECTION, "PUT",
              {"readingDirection": "RIGHT_TO_LEFT"})
    run.check("choose by default", chosen, READING_DIRECTION, "PUT",
              {"readingDirection": None})
    run.check("choose for nothing", "/series/nope/reading-direction", READING_DIRECTION,
              "PUT", {"readingDirection": "VERTICAL"})


# The code is deliberately not set nor cleared here, for the reason the deletions above are
# not driven: pointed at a real library, a shape check that changed the household's code would
# lock its restricted profiles in, or let them out. A profile is made and taken away again,
# and the reading preferences are written back exactly as they were read.
def profiles(run):
    print("— profiles —")
    who = run.check("who reads", PROFILES, PROFILES)
    run.check("switch without a device", "/profiles/active", "/profiles/active", "PUT",
              {"id": "default"})
    # A colour no profile holds yet, from the palette the contract itself declares: a real
    # library may have taken some, and a copy of the list here would drift from it.
    palette = run.contract.spec["components"]["schemas"]["Profile"]["properties"]["color"]["enum"]
    taken = {p.get("color") for p in (who or {}).get("profiles", [])}
    free = next((c for c in palette if c not in taken), palette[0])
    made = run.check("add a reader", PROFILES, PROFILES, "POST",
                     {"name": "Conformance", "color": free, "kind": "reader"})
    if isinstance(made, dict) and "id" in made:
        one = f"/profiles/{made['id']}"
        run.check("rename it", one, ONE_PROFILE, "PATCH", {"name": "Conformance 2"})
        run.check("delete it", one, ONE_PROFILE, "DELETE")
    run.check("patch unknown profile", "/profiles/nope", ONE_PROFILE, "PATCH", {"name": "x"})
    kept = run.check("reading preferences", READING, READING)
    # Only what was actually read: writing `{}` after a failed read would erase a real
    # profile's preferences on the server this was pointed at.
    if run.last_status == 200 and isinstance(kept, dict):
        run.check("write them back", READING, READING, "PUT", kept)
    run.check("devices", "/devices", "/devices")
    run.check("place unknown device", "/devices/nope", ONE_DEVICE, "PATCH",
              {"profile": "default", "kept": False})
    run.check("remove unknown device", "/devices/nope", ONE_DEVICE, "DELETE")


# A key from `LEAF_KEYS` has no profile, and a personal library belongs to one: so it is told
# there is none to make, open or change, and that is what these check — the shape of each
# refusal against the contract. Making one would leave an encrypted library on whichever server
# this was pointed at, which a shape check has no business doing.
# What the checks send where a secret is expected: a string of the length the contract asks
# for, nothing a person would choose. A name of its own, so that the analyser does not read a
# credential in a literal that is only shaped like one.
LONG_ENOUGH = "a long enough one"


# The writes that are driven only against something that is not there: a shape check aimed at a
# real library must not change it, and the refusal of a write is as much a part of the contract
# as its success — the 404 of an unknown id, the 409 of a library that is closed. Each of these
# answers before it touches anything.
NOWHERE = "nope"
# The shapes of an id the server would have issued: an import's and a received file's. Anything
# else is refused as `invalid id` before the lookup, and the 404 that is declared never shows.
NO_IMPORT = "imp_deadbeef"
NO_INTAKE = "rcv_deadbeefdeadbeef"
JUNK = b"not what the route asks for"
ONE_BYTE = b"x"


def refusals(run):
    print("— writes with nothing to write to —")
    run.check("erase an unknown series", f"/series/{NOWHERE}", ONE_SERIES, "DELETE")
    run.check("erase an unknown entry", f"/entries/{NOWHERE}", ONE_ENTRY, "DELETE")
    run.check("cover of an unknown series", f"/series/{NOWHERE}/cover", SERIES_COVER, "PUT",
              JUNK, {"Content-Type": "image/png"})
    run.check("clear the cover of nothing", f"/series/{NOWHERE}/cover", SERIES_COVER, "DELETE")
    run.check("cover of an unknown entry", f"/entries/{NOWHERE}/cover", ENTRY_COVER, "PUT",
              JUNK, {"Content-Type": "image/png"})
    run.check("clear the cover of no entry", f"/entries/{NOWHERE}/cover", ENTRY_COVER, "DELETE")
    run.check("rescan an unknown series", f"/series/{NOWHERE}/rescan", "/series/{id}/rescan", "POST")
    run.check("rescan an unknown entry", f"/entries/{NOWHERE}/rescan", "/entries/{id}/rescan", "POST")
    run.check("move an unknown work", f"/works/{NOWHERE}/move", "/works/{id}/move", "POST",
              {"universeId": None})
    run.check("a file that is no volume", "/entries", "/entries", "POST", JUNK,
              {"X-Leaf-Name": "Nothing.txt"})
    run.check("a drop of nothing", DROP, DROP, "POST", {"name": "nothing.cbz"})
    run.check("send to an unknown import", f"/import/{NO_IMPORT}/file?path=a.cbz", "/import/{id}/file",
              "PUT", ONE_BYTE, {"Content-Range": "bytes 0-0/1"})
    run.check("commit an unknown import", f"/import/{NO_IMPORT}/commit", "/import/{id}/commit", "POST",
              {"decisions": []})
    run.check("send to an unknown intake", f"/intake/{NO_INTAKE}/file", "/intake/{id}/file", "PUT",
              ONE_BYTE, {"Content-Range": "bytes 0-0/1"})
    run.check("file an unknown intake", f"/intake/{NO_INTAKE}/file", "/intake/{id}/file", "POST",
              {"seriesId": NOWHERE})


def linking(run):
    print("— linking —")
    run.check("link with a code nobody issued", "/link", "/link", "POST",
              {"code": "NOTACODE", "name": "Conformance"})
    run.check("an unknown code", f"/link/codes/{NOWHERE}", LINK_CODE)
    run.check("withdraw an unknown code", f"/link/codes/{NOWHERE}", LINK_CODE, "DELETE")
    # A key of `LEAF_KEYS` is no linked device: it has no name to change and no place to leave.
    run.check("rename the device of no device", DEVICE, DEVICE, "PATCH", {"name": "Conformance"})
    run.check("remove the device of no device", DEVICE, DEVICE, "DELETE")
    # A code is made and withdrawn again, as a reader is: it is worth nothing to anyone unlinked.
    made = run.check("issue a code", "/link/codes", "/link/codes", "POST")
    if run.last_status == 201 and isinstance(made, dict) and "id" in made:
        run.check("read it back", f"/link/codes/{made['id']}", LINK_CODE)
        run.check("withdraw it", f"/link/codes/{made['id']}", LINK_CODE, "DELETE")


def libraries(run):
    print("— libraries —")
    run.check("libraries", LIBRARIES, LIBRARIES)
    run.check("make without a profile", PERSONAL, PERSONAL, "POST",
              {"password": LONG_ENOUGH, "color": "bleu"})
    run.check("unlock without a profile", f"{PERSONAL}/unlock", f"{PERSONAL}/unlock", "POST",
              {"password": LONG_ENOUGH})
    run.check("lock without a profile", f"{PERSONAL}/lock", f"{PERSONAL}/lock", "POST")
    run.check("delete a library nobody has", f"{PERSONAL}/nope", ONE_PERSONAL, "DELETE")
    run.check("recolour without a profile", f"{PERSONAL}/color", f"{PERSONAL}/color", "PUT",
              {"color": "bleu"})
    run.check("change the password of nobody", f"{PERSONAL}/password", f"{PERSONAL}/password", "PUT",
              {"current": LONG_ENOUGH, "next": LONG_ENOUGH})
    run.check("recover without a profile", f"{PERSONAL}/recover", f"{PERSONAL}/recover", "POST",
              {"recoveryKey": LONG_ENOUGH, "password": LONG_ENOUGH})
    run.check("open a common library that is not sealed", "/libraries/common/unlock",
              "/libraries/common/unlock", "POST", {"recoveryKey": LONG_ENOUGH})


def importing(run):
    print("— import —")
    run.check("drop listing", DROP, DROP)
    run.check("waiting intake", "/intake", "/intake")
    # Reserved, followed, and abandoned. A route nobody walks is a route whose schema
    # nobody checks, and these three were written together.
    held = run.check("preflight", "/preflight", "/preflight", "POST",
                     {"name": "Tome 1.cbz", "size": 4})
    if held:
        run.check("staged file", f"/intake/{held['id']}", "/intake/{id}")
        run.check("abandon staged", f"/intake/{held['id']}", "/intake/{id}", "DELETE")
    run.check("open imports", IMPORT, IMPORT)
    opened = run.check("open import", IMPORT, IMPORT, "POST",
                       {"root": "Essai", "files": [{"path": "Tome 1.cbz", "size": 4}]})
    run.check("unknown import", "/import/imp_deadbeef", ONE_IMPORT)
    # A refused opening has no id: said once, and not a TypeError that hides every check after it.
    if not (isinstance(opened, dict) and "id" in opened):
        run.fail("open import", "no import was opened, so none can be followed or abandoned")
    else:
        run.check("import state", f"/import/{opened['id']}", ONE_IMPORT)
        run.check("abandon import", f"/import/{opened['id']}", ONE_IMPORT, "DELETE")
    run.check("cleanup", "/cleanup", "/cleanup", "POST", {"root": "Essai", "files": []})
    # The scan and the cache are the library's own upkeep, and what this run did before is
    # all they would act on: last, so that nothing above reads a library half-scanned.
    run.check("scan", SCAN, SCAN, "POST")
    run.check("forget the cache", "/cache", "/cache", "DELETE")


# What this run does not call, and why. Every other operation of the contract is driven, or the
# run says so and fails: the first version drove about half of them and said nothing of the rest.
NOT_DRIVEN = {
    ("PUT", "/profiles/code"): "sets the household's code: aimed at a real library it would lock "
                               "its restricted profiles in",
    ("DELETE", "/profiles/code"): "clears the household's code: aimed at a real library it would "
                                  "let its restricted profiles out",
    ("POST", "/profiles/code/recover"): "sets the code again from the recovery code, which is "
                                        "the household's, not a fixture's",
    ("POST", "/profiles/code/recovery"): "makes a new recovery code and retires the one the "
                                         "household wrote down",
}


def coverage(run):
    """The count of operations driven, and the lines to say when it is not what it should be."""
    every = run.contract.operations()
    driven = [op for op in every if op in run.driven]
    problems = [f"{method} {template} — in the contract, driven nowhere and not in NOT_DRIVEN"
                for method, template in every if (method, template) not in run.driven
                and (method, template) not in NOT_DRIVEN]
    problems += [f"{method} {template} — listed in NOT_DRIVEN and driven all the same"
                 for (method, template), _reason in NOT_DRIVEN.items() if (method, template) in run.driven]
    problems += [f"{method} {template} — listed in NOT_DRIVEN, and the contract no longer has it"
                 for (method, template), _reason in NOT_DRIVEN.items() if (method, template) not in every]
    return len(every), len(driven), problems


def the_guard(run):
    """Only when a key was given: without one there is nothing for the guard to refuse."""
    print("— the guard —")
    run.check("no key", SERIES, SERIES, headers={"X-Leaf-Key": ""})


ALLOW_WRITES = "--allow-writes-on-real-server"


def on_this_machine(base):
    """Whether `base` names this machine: a loopback address, or `localhost`."""
    host = urllib.parse.urlsplit(base).hostname or ""
    if host == "localhost":
        return True
    try:
        return ipaddress.ip_address(host).is_loopback
    except ValueError:
        return False


def main(argv=None, contract=CONTRACT):
    argv = sys.argv[1:] if argv is None else argv
    allowed = ALLOW_WRITES in argv
    argv = [a for a in argv if a != ALLOW_WRITES]
    base = argv[0] if argv else DEFAULT_BASE
    key = argv[1] if len(argv) > 1 else ""
    pin = (argv[2] if len(argv) > 2 else "").replace(":", "").lower()

    if not allowed and not on_this_machine(base):
        print(
            f"✗ refusing {base}: this run writes (renames, deletes, empties the cache, starts a "
            f"scan, links devices) and that server is not on this machine. Run it against a copy "
            f"of the library, or pass {ALLOW_WRITES} if this really is the server to write on.",
            file=sys.stderr,
        )
        return 2

    try:
        context = trust(base, pin)
    except ValueError as refusal:
        print(str(refusal), file=sys.stderr)
        return 2

    run = Run(Server(base, key, context), Contract.read(contract))
    series, entry = reading(run)
    if series is not None and entry is not None:
        progress(run, series, entry)
        records(run, series, entry)
    profiles(run)
    refusals(run)
    linking(run)
    libraries(run)
    importing(run)
    if key:
        the_guard(run)

    print()
    total, driven, problems = coverage(run)
    print(f"{driven} of {total} operations driven; {len(NOT_DRIVEN)} left alone on purpose")
    for method, template in sorted(NOT_DRIVEN):
        print(f"  · {method} {template}: {NOT_DRIVEN[(method, template)]}")
    for problem in problems:
        print(f"  ✗ {problem}")
        run.failures.append(problem)
    if run.failures:
        print(f"{len(run.failures)} divergence(s) between the server and its contract")
        return 1
    print("the server answers what the contract promises")
    return 0


if __name__ == "__main__":
    sys.exit(main())
