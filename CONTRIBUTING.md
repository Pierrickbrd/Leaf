# Working on Leaf

How Leaf is built, tested and released. The [licence](LICENSE) permits no modification of the
code by others, so pull requests from outside are not accepted; issues are welcome.

Leaf is four blocks with four toolchains, coupled by one file:

```
contract/   the API, as an OpenAPI file — the only coupling between the blocks
server/     Rust · cargo             the server
desktop/    C++ / QML · cmake        the application, for Linux and Windows
android/    Kotlin / Compose · gradle  the application, for phones
tools/      Python                   the guards that keep the blocks in step, and release tools
assets/     fonts and logo, owned by neither
packaging/  the Flatpak manifest, the container image, and the package lists of Ubuntu
```

There is deliberately no attempt to unify the builds: cargo has no reason to know that cmake
exists. They share a repository because a contract change should be one commit, not two.

## Building and testing

```bash
# the server — Rust 1.98 or later, and `nasm` on an x86 machine (the AVIF decoder assembles its hot loops)
cd server
cargo fmt --check
cargo clippy --all-targets -- -D warnings   # warnings are errors
cargo test --all-targets
cargo test --test scan -- name_of_the_test  # one test

# the application — the packages are listed once, in packaging/ubuntu/client-build.txt
sudo apt-get install $(grep -Ev '^(#|$)' packaging/ubuntu/client-build.txt) xauth xvfb
cd desktop
cmake -S . -B build -G Ninja && cmake --build build
xvfb-run -a ctest --test-dir build --output-on-failure
tests/opens.sh build/leaf-desktop           # linking is not opening

# the phone application — JDK 21 and the Android SDK; warnings are errors here too
cd android
./gradlew testDebugUnitTest assembleDebug   # the debug build installs beside the real one ("Leaf (essai)")

# the guards, from the repository root
python3 -m unittest discover -s tools -p 'test_*.py'
python3 tools/fixture.py /tmp/leaf                       # a small library on disk
python3 tools/conformance.py <url> <key>                 # every answer against the contract; it WRITES, so only a server on this machine (a copy: tools/fixture.py)
python3 tools/client_knows_the_contract.py               # every declared field, read by the client
python3 tools/bytes_stay_utf8.py                         # refuses Latin-1 in the client
python3 tools/android_speaks_every_language.py           # every string of the phone application, in every language
```

**`xvfb-run`, and not a bare `ctest`.** One test drives a real window with synthetic pointer
and key events, and the cursor it moves is the X server's: run on a desktop in use, it hovers
whatever your own windows leave under it. Under `xvfb-run` it has a display of its own.
`ctest` also runs the Python guards, so a guard that stopped finding anything is noticed.

`tools/qt64.sh` builds the application against Qt 6.4, the oldest Qt it supports (the one of
Ubuntu 24.04), when your machine has a newer one.

The Windows application is built with MSYS2's UCRT64 packages; `.github/workflows/windows.yml`
is the exact recipe, from the packages to the installer.

## Conventions

- **Warnings are errors in every block**: `-D warnings` for Rust, `-Werror` for C++.
- **Tests are named as sentences** — `patching_something_that_is_not_there_is_a_404` — and
  each exists because that exact thing was once wrong.
- **Comments say why**, with the measurement or the incident that made it matter, not what
  the next line does.
- **Every literal in the application is `u"…"_s`** — UTF-16, which carries a title in any
  script. `bytes_stay_utf8.py` refuses the word `Latin1` anywhere: a string read as Latin-1
  turns `é` into `Ã©`, a valid string that is simply the wrong one, and no run-time test
  catches it.
- **Every French string lives in `desktop/src/Words.cpp`**, with the typography its header
  states; the other languages are `desktop/translations/*.ts`.
- **Commits follow [Conventional Commits](https://www.conventionalcommits.org/)**:
  `type(scope): subject`, the scope being the block (`server`, `desktop`, `contract`,
  `tools`, `install`, `ci`). The body lists what changed, one line per change, naming where.

## Branches

- `main` is the one branch: work lands there through pull requests, and a release is a tag on
  it. SonarCloud's free plan analyses `main` alone, so every merge is graded as it lands, not
  at the release.
- Work happens on `feature/…`, `fix/…`, `docs/…` or `chore/…` branches cut from `main`, and
  merged back without fast-forward, so that each branch stays visible in the history.

## Versions and releases

Leaf follows [Semantic Versioning](https://semver.org/). The version is written in one place,
the `VERSION` file at the root:

- CMake reads it for the application, which reports it with `leaf-desktop --version`;
- the server's build refuses to compile when `server/Cargo.toml` says otherwise, and
  `leaf-server --version` reports it;
- every package and installer is named after it, and the Flatpak metainfo lists it as its
  latest release;
- the phone application's `versionName` is it, and its `versionCode` is `major × 10000 +
  minor × 100 + patch` (1.1.0 is 10100), the whole number Android compares to decide that an
  update is one.

To release `X.Y.Z`:

1. On `release/X.Y.Z`, cut from `main`, write `X.Y.Z` in `VERSION` and in
   `server/Cargo.toml` (then `cargo update -p leaf-server` for `Cargo.lock`), and give
   `CHANGELOG.md` a section `## X.Y.Z — YYYY-MM-DD`, and the Flatpak metainfo
   (`packaging/flatpak/io.github.pierrickbrd.Leaf.metainfo.xml`) a first `<release>` of the
   same version and date. Merge it into `main` through a pull request.
2. `python3 tools/release_notes.py vX.Y.Z` must print that section: it is what the release
   page will say, and it refuses a tag that disagrees with `VERSION` or a metainfo that
   lists another release last.
3. The `ci` run of that merge is SonarCloud's analysis of `main`, and its quality gate must
   pass. If it does not, nothing is released: fix it through another pull request.
4. Once that run has ended, tag the merge: `git tag -a vX.Y.Z -m "Leaf X.Y.Z"` on `main`,
   and `git push origin vX.Y.Z`. The `release` workflow asks SonarCloud first
   (`tools/sonar_gate.py`), and refuses a commit its analysis of `main` has not passed.
5. The `release` workflow runs `ci` whole — every test, every package built and installed
   where people install it, the update from this release to the next proved — and opens a
   **draft** release with the changelog section as its notes: the server's Debian and RPM
   packages and static binaries for x86-64 and ARM64, the Windows installers of the server
   and the application, the application's Debian package and Flatpak bundles, the phone application's APK
   (`Leaf-X.Y.Z-android.apk`), `install.sh`, the public key `leaf.asc` and `SHA256SUMS`. It
   signs the packages with the secret `LEAF_GPG_PRIVATE_KEY`, and the APK with the key held in
   `LEAF_ANDROID_KEYSTORE_BASE64`, `LEAF_ANDROID_KEYSTORE_PASSWORD`, `LEAF_ANDROID_KEY_ALIAS`
   and `LEAF_ANDROID_KEY_PASSWORD`. **That key never changes**: a phone refuses an update
   signed with another, so a lost key is an application every user must remove and install
   again.
6. Read the draft, then publish it. Publishing is what reaches machines: the workflow then
   adds the packages to the signed apt, rpm and Flatpak repositories on Pages (the
   `gh-pages` branch, `tools/publish_repos.sh`) and pushes the container image to
   `ghcr.io/pierrickbrd/leaf-server`. Until then nothing an installed Leaf updates from has
   moved: `install.sh` and the update notices only ever read the latest published release.

The `release` workflow can also be run by hand from the Actions tab: it builds everything and
publishes nothing, and does not ask SonarCloud: it is how to know everything builds before
the release is merged.

## History

The history before 1.0.0 was reconstructed from the development of the project, to start the
public repository clean: each commit's author date is when the work was done, its commit date
when it was recorded.
