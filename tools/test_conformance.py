"""The conformance check, run against a server invented from the contract itself.

The server here answers whatever `openapi.yaml` says it should, generated from the schema
for the status it returns. That makes the happy run circular on purpose: what is being
tested is not the server — there is none — but that every check in the list is reached, that
a divergence is caught and named, and that a broken contract is reported as a broken
contract rather than a broken server.

    python3 -m unittest discover -s tools -p 'test_*.py'
"""

import contextlib
import hashlib
import http.server
import io
import json
import pathlib
import re
import tempfile
import threading
import unittest
import urllib.error
from unittest import mock

import conformance
from conformance import Contract, Run, Server, main, trust


def an_instance(schema, contract, depth=0):
    """The smallest value that satisfies `schema`.

    Enough of JSON Schema for this contract and no more: objects keep only their required
    properties, arrays hold exactly one element, and a `$ref` is followed once.
    """
    schema = contract.resolve(schema) if depth == 0 else schema
    for combinator in ("oneOf", "anyOf", "allOf"):
        if combinator in schema:
            return an_instance(schema[combinator][0], contract, depth + 1)
    if "enum" in schema:
        return schema["enum"][0]
    kind = schema.get("type")
    if isinstance(kind, list):
        kind = next((k for k in kind if k != "null"), "string")
    if kind == "object":
        properties = schema.get("properties", {})
        return {
            name: an_instance(properties[name], contract, depth + 1)
            for name in schema.get("required", [])
            if name in properties
        }
    if kind == "array":
        item = schema.get("items")
        return [an_instance(item, contract, depth + 1)] if item else []
    if kind == "integer":
        return 1
    if kind == "number":
        return 1.0
    if kind == "boolean":
        return False
    if kind == "null":
        return None
    return "x"


class FromTheContract(http.server.BaseHTTPRequestHandler):
    """Answers every route the way the contract says it will."""

    contract = None
    templates = ()
    perturb = None
    # `(METHOD, template) -> status`: answers that status, as a server refusing would.
    forced = {}
    # `(METHOD, template) -> (content type, bytes)`: answers that body whatever the contract says.
    chatty = {}

    def log_message(self, *_):
        pass

    def _template(self, path):
        for template, pattern in self.templates:
            if pattern.fullmatch(path):
                return template
        return None

    def _answer(self):
        path = self.path.split("?")[0]
        template = self._template(path)
        operation = (self.contract.spec["paths"].get(template) or {}).get(self.command.lower())
        if operation is None:
            self.send_response(404)
            self.end_headers()
            return
        declared = operation.get("responses", {})
        said = self.chatty.get((self.command, template))
        if said:
            self.send_response(int(next(s for s in declared if s.startswith("2"))))
            self.send_header("Content-Type", said[0])
            self.send_header("Content-Length", str(len(said[1])))
            self.end_headers()
            self.wfile.write(said[1])
            return
        # A made-up id asks for the "not there" answer, which is what the run checks next to
        # every "here it is". Otherwise the first success — the contract does not list its
        # responses in numerical order, and /series/{id}/entries declares 403 before 200.
        missing = "nope" in path or "deadbeef" in path
        forced = self.forced.get((self.command, template))
        if forced:
            status = str(forced)
        elif missing and "404" in declared:
            status = "404"
        else:
            status = next((s for s in declared if s.startswith("2")), next(iter(declared)))
        content = self.contract.resolve(declared.get(status, {})).get("content", {})
        schema = (content.get("application/json") or {}).get("schema")

        body = b""
        if schema is not None:
            value = an_instance(schema, self.contract)
            if self.perturb:
                value = self.perturb(template, value)
            body = json.dumps(value).encode()
        self.send_response(int(status))
        if body:
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if body:
            self.wfile.write(body)

    do_GET = do_POST = do_PUT = do_PATCH = do_DELETE = _answer


def templates_of(contract):
    """Each path template, with the regex that recognises a real path as one of it."""
    out = []
    for template in contract.spec["paths"]:
        # Any `{name}` is one segment: a template that spells its parameter another way — a
        # profile's id is `{profileId}` — would otherwise be a route the stand-in never knew.
        pattern = re.sub(r"\\\{[A-Za-z]+\\\}", r"[^/]+", re.escape(template))
        out.append((template, re.compile(pattern)))
    # Longest first, so /series/{id}/entries wins over /series/{id}; and a literal before a
    # parameter of the same place, as the real router does: /libraries/personal/lock is the
    # route of that name and not the library of a profile called « lock ».
    return sorted(out, key=lambda t: (t[0].count("{"), -len(t[0])))


@contextlib.contextmanager
def a_server(contract, perturb=None, forced=None, chatty=None):
    # `staticmethod`, because a plain function put on a class becomes a bound method and
    # would be handed `self` as its first argument.
    handler = type("Bound", (FromTheContract,), {
        "contract": contract,
        "templates": templates_of(contract),
        "perturb": staticmethod(perturb) if perturb else None,
        "forced": forced or {},
        "chatty": chatty or {},
    })
    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    thread = threading.Thread(target=httpd.serve_forever, daemon=True)
    thread.start()
    try:
        yield f"http://127.0.0.1:{httpd.server_address[1]}"
    finally:
        httpd.shutdown()
        httpd.server_close()
        thread.join(timeout=5)


def quietly(*argv):
    said = io.StringIO()
    with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
        code = main(list(argv))
    return code, said.getvalue()


CONTRACT = Contract.read(conformance.CONTRACT)
# The calls one run makes, listed lines of `✓` and `·`: `NOT_DRIVEN` ones are not among them. A
# call added to the run raises this, on purpose, so that it is a decision somebody took.
CHECKS = 103


def calls_in(said):
    """The lines saying a call was made: what is above the count of operations, which lists
    the ones left alone with the same sign."""
    return said.split(" operations driven")[0].count("  ✓") + said.split(" operations driven")[0].count("  ·")


class RunsEveryCheck(unittest.TestCase):
    def test_a_server_that_answers_the_contract_passes(self):
        with a_server(CONTRACT) as base:
            code, said = quietly(base)
        self.assertEqual(code, 0, said)
        self.assertIn("the server answers what the contract promises", said)
        for stage in ("— reading —", "— progress —", "— records —", "— profiles —",
                      "— writes with nothing to write to —", "— linking —", "— libraries —",
                      "— import —"):
            self.assertIn(stage, said)
        self.assertNotIn("✗", said)

    def test_every_check_in_the_list_is_reached(self):
        with a_server(CONTRACT) as base:
            _, said = quietly(base)
        # One line per check, and the count is the thing: a stage that stopped early would
        # leave the rest silently unrun.
        self.assertEqual(calls_in(said), CHECKS)

    def test_a_key_brings_the_guard_out(self):
        with a_server(CONTRACT) as base:
            code, said = quietly(base, "a-key")
        self.assertEqual(code, 0, said)
        self.assertIn("— the guard —", said)
        self.assertEqual(calls_in(said), CHECKS + 1)

    def test_an_answer_that_diverges_is_named_and_fails_the_run(self):
        def drop_the_name(template, value):
            if template == "/series/{id}" and isinstance(value, dict):
                value.pop("name", None)
            return value

        with a_server(CONTRACT, perturb=drop_the_name) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("divergence(s) between the server and its contract", said)
        self.assertIn("'name' is a required property", said)


class WritesOnlyOnThisMachine(unittest.TestCase):
    """It renames, deletes, empties the cache and links devices: a base URL out of a shell
    history must not be the whole distance between a check and somebody's reading positions."""

    def test_a_server_on_another_machine_is_refused_before_any_call(self):
        for base in ("http://192.0.2.7:8081", "https://leaf.example", "http://10.0.0.5"):
            with self.subTest(base=base), mock.patch("urllib.request.urlopen") as called:
                code, said = quietly(base, "key")
                self.assertEqual(code, 2, said)
                self.assertIn("not on this machine", said)
                called.assert_not_called()

    def test_this_machine_is_never_refused(self):
        for base in ("http://127.0.0.1:1", "http://127.4.5.6:1", "http://localhost:1", "http://[::1]:1"):
            with self.subTest(base=base):
                self.assertTrue(conformance.on_this_machine(base), base)

    def test_a_real_server_is_driven_when_the_option_says_so(self):
        # Refused without the option, so the option is what lets the first call go out.
        with mock.patch("urllib.request.urlopen", side_effect=urllib.error.URLError("down")) as called:
            with self.assertRaises(urllib.error.URLError):
                quietly("http://192.0.2.7:8081", "key", conformance.ALLOW_WRITES)
        self.assertTrue(called.called)


class SaysWhatItDidNotDrive(unittest.TestCase):
    """The first version drove about half of the operations and said nothing of the rest."""

    def test_the_run_counts_the_operations_it_drove_and_the_ones_it_left_alone(self):
        with a_server(CONTRACT) as base:
            _, said = quietly(base)
        total = len(CONTRACT.operations())
        self.assertIn(f"{total - len(conformance.NOT_DRIVEN)} of {total} operations driven", said)
        for method, template in conformance.NOT_DRIVEN:
            self.assertIn(f"· {method} {template}:", said)

    def test_an_operation_the_contract_gained_and_nobody_drives_fails_the_run(self):
        spec = json.loads(json.dumps(CONTRACT.spec))
        spec["paths"]["/brand-new"] = {"get": {"responses": {"200": {"description": "here"}}}}
        with tempfile.TemporaryDirectory() as folder:
            path = pathlib.Path(folder, "openapi.yaml")
            path.write_text(json.dumps(spec), encoding="utf-8")
            with a_server(CONTRACT) as base:
                said = io.StringIO()
                with contextlib.redirect_stdout(said):
                    code = main([base], contract=str(path))
        self.assertEqual(code, 1)
        self.assertIn("GET /brand-new — in the contract, driven nowhere and not in NOT_DRIVEN", said.getvalue())

    def test_a_left_alone_operation_that_is_driven_all_the_same_is_named(self):
        with mock.patch.dict(conformance.NOT_DRIVEN, {("GET", "/health"): "a reason"}):
            with a_server(CONTRACT) as base:
                code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("GET /health — listed in NOT_DRIVEN and driven all the same", said)

    def test_a_left_alone_operation_the_contract_no_longer_has_is_named(self):
        with mock.patch.dict(conformance.NOT_DRIVEN, {("GET", "/gone"): "a reason"}):
            with a_server(CONTRACT) as base:
                code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("GET /gone — listed in NOT_DRIVEN, and the contract no longer has it", said)


class SaysWhenTheServerDiverges(unittest.TestCase):
    """One divergence tested was the property removed; a server drifts in other ways."""

    def test_a_number_spelled_as_text_is_named(self):
        def as_text(template, value):
            if template == "/health" and isinstance(value, dict) and "api" in value:
                value["api"] = str(value["api"])
            return value

        with a_server(CONTRACT, perturb=as_text) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("is not of type 'integer'", said)

    def test_a_status_the_contract_does_not_declare_is_named(self):
        with a_server(CONTRACT, forced={("GET", "/health"): 418}) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("the contract declares no 418 for GET /health", said)

    def test_a_body_where_the_contract_declares_none_is_named(self):
        # A 204 carries no body whatever a server writes; a 202 declared without one does.
        chatty = {("POST", "/libraries/common/unlock"): ("application/json", b'{"left": "over"}')}
        with a_server(CONTRACT, chatty=chatty) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("the contract declares no body, the server sent one", said)

    def test_a_file_of_another_kind_than_the_contract_says_is_named(self):
        chatty = {("GET", "/series/{id}/files/{index}"): ("text/html", b"<p>an error page</p>")}
        with a_server(CONTRACT, chatty=chatty) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("a text/html, the contract declares application/octet-stream", said)

    def test_text_where_the_contract_promises_json_is_a_divergence_not_a_crash(self):
        chatty = {("GET", "/health"): ("text/plain", b"ok")}
        with a_server(CONTRACT, chatty=chatty) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("health", said)


class DoesNotCrashOnWhatItNeeds(unittest.TestCase):
    def test_a_library_with_no_series_is_reported_not_raised(self):
        def empty(template, value):
            if template == "/series" and isinstance(value, dict):
                value["items"] = []
            return value

        with a_server(CONTRACT, perturb=empty) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("the library holds no series", said)
        # The rest of the run still happens: what needs no series is checked all the same.
        self.assertIn("— profiles —", said)

    def test_a_series_with_no_entry_is_reported_not_raised(self):
        def empty(template, value):
            if template == "/series/{id}/entries":
                return []
            return value

        with a_server(CONTRACT, perturb=empty) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("holds no entry", said)

    def test_an_import_that_will_not_open_is_reported_not_raised(self):
        # `POST /import` refused (409): there is no id to follow, and the TypeError that used to
        # come out of it hid every check after.
        with a_server(CONTRACT, forced={("POST", "/import"): 409}) as base:
            code, said = quietly(base)
        self.assertEqual(code, 1)
        self.assertIn("no import was opened", said)


class ReadsTheContract(unittest.TestCase):
    def test_a_ref_is_followed(self):
        contract = Contract({"components": {"schemas": {"A": {"type": "string"}}}})
        self.assertEqual(contract.resolve({"$ref": "#/components/schemas/A"}),
                         {"type": "string"})

    def test_a_ref_that_points_at_itself_stops(self):
        # A schema that contains itself — a chapter holding chapters — would otherwise
        # recurse until Python gave up.
        contract = Contract({"components": {"schemas": {
            "Node": {"type": "object",
                     "properties": {"child": {"$ref": "#/components/schemas/Node"}}}}}})
        self.assertEqual(
            contract.resolve({"$ref": "#/components/schemas/Node"}),
            {"type": "object", "properties": {"child": {}}},
        )

    def test_a_list_of_refs_is_followed_through(self):
        contract = Contract({"components": {"schemas": {"A": {"type": "integer"}}}})
        self.assertEqual(contract.resolve([{"$ref": "#/components/schemas/A"}, 3]),
                         [{"type": "integer"}, 3])

    def test_an_operation_the_contract_does_not_declare(self):
        schema, why = Contract({"paths": {}}).schema_for("/series", "GET", 200)
        self.assertIsNone(schema)
        self.assertIn("declares no GET /series", why)

    def test_a_status_the_contract_does_not_declare(self):
        contract = Contract({"paths": {"/series": {"get": {"responses": {"200": {}}}}}})
        schema, why = contract.schema_for("/series", "GET", 500)
        self.assertIsNone(schema)
        self.assertIn("declares no 500", why)

    def test_a_response_that_declares_no_body(self):
        contract = Contract(
            {"paths": {"/x": {"delete": {"responses": {"204": {"description": "gone"}}}}}}
        )
        schema, why = contract.schema_for("/x", "DELETE", 204)
        self.assertIsNone(schema)
        self.assertIsNone(why)


class SaysWhenTheContractIsTheProblem(unittest.TestCase):
    def test_an_undeclared_operation_is_reported_against_the_contract(self):
        contract = Contract({"paths": {}})
        with a_server(CONTRACT) as base:
            run = Run(Server(base), contract)
            with contextlib.redirect_stdout(io.StringIO()) as said:
                run.check("health", "/health", "/health")
        self.assertEqual(len(run.failures), 1)
        self.assertIn("the contract declares no GET /health", said.getvalue())


class TrustsOnlyWhatItWasPinned(unittest.TestCase):
    """The pinning story, with the handshake replaced rather than staged.

    A real self-signed server would test OpenSSL; what matters here is the decision made
    about the certificate it offers, which is this script's alone.
    """

    DER = b"the bytes of a certificate"

    @contextlib.contextmanager
    def offering(self):
        with mock.patch.object(conformance.ssl, "get_server_certificate", return_value="PEM"), \
             mock.patch.object(conformance.ssl, "PEM_cert_to_DER_cert", return_value=self.DER):
            yield hashlib.sha256(self.DER).hexdigest()

    def test_plain_http_needs_no_context_at_all(self):
        self.assertIsNone(trust("http://127.0.0.1:8477", ""))

    def test_no_fingerprint_is_refused_and_the_one_offered_is_named(self):
        # Naming it is the point: it is how you get the fingerprint to pin in the first
        # place, without reading it off the server's startup log.
        with self.offering() as digest:
            with self.assertRaises(ValueError) as refused:
                trust("https://leaf.example:8443", "")
        self.assertIn("pass its fingerprint", str(refused.exception))
        self.assertIn(digest, str(refused.exception))

    def test_a_fingerprint_that_is_not_the_one_offered_is_refused(self):
        with self.offering() as digest:
            with self.assertRaises(ValueError) as refused:
                trust("https://leaf.example:8443", "0" * 64)
        self.assertIn("not the one pinned", str(refused.exception))
        self.assertIn(digest, str(refused.exception))

    def test_a_host_with_no_port_is_read_as_443(self):
        with self.offering(), mock.patch.object(conformance.ssl, "get_server_certificate") as got:
            got.return_value = "PEM"
            with self.assertRaises(ValueError):
                trust("https://leaf.example", "")
            got.assert_called_once_with(("leaf.example", 443))

    def test_the_pinned_certificate_becomes_the_only_authority(self):
        made = mock.MagicMock()
        with self.offering() as digest, \
             mock.patch.object(conformance.ssl, "create_default_context", return_value=made) as build, \
             contextlib.redirect_stdout(io.StringIO()) as said:
            context = trust("https://leaf.example:8443", digest)
        self.assertIs(context, made)
        build.assert_called_once_with(cadata="PEM")
        self.assertEqual(made.minimum_version, conformance.ssl.TLSVersion.TLSv1_2)
        self.assertIn("certificate pinned", said.getvalue())

    def test_a_fingerprint_may_be_pasted_with_its_colons(self):
        # It is printed colon-separated and upper-case; nobody should have to reformat it.
        with self.offering() as digest, \
             mock.patch.object(conformance.ssl, "create_default_context", mock.MagicMock()):
            spaced = ":".join(digest[i:i + 2] for i in range(0, len(digest), 2)).upper()
            # Past the pin, and then into a call that is refused: as far as this needs to go. The
            # refusal is made here, not by a resolver: this used to need a DNS lookup of a name
            # that is only reserved to answer nothing.
            with mock.patch.object(conformance.urllib.request, "urlopen",
                                   side_effect=urllib.error.URLError("refused")):
                with self.assertRaises(urllib.error.URLError):
                    quietly("https://leaf.example:8443", "", spaced, conformance.ALLOW_WRITES)

    def test_a_refusal_stops_the_run_before_a_single_call(self):
        with self.offering():
            code, said = quietly("https://leaf.example:8443", "", "0" * 64, conformance.ALLOW_WRITES)
        self.assertEqual(code, 2)
        self.assertIn("not the one pinned", said)


if __name__ == "__main__":
    unittest.main()
