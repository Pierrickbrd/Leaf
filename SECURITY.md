# Security policy

## Supported versions

Fixes are made to the latest release only. Installed with `install.sh`, Flatpak or Docker, the
system's own updates bring it; on Windows, Settings › About installs the application's, and
the latest release's installer the server's. [docs/install.md](docs/install.md#updates) has
each.

## Reporting a vulnerability

Please do not open a public issue. Report it privately from the repository's **Security**
tab, with « Report a vulnerability », and include the version (`leaf-server --version`,
`leaf-desktop --version`), what an attacker needs (a linked device, the network, the
machine), and the steps that show it.

Once a fix is released, the advisory is published, with credit to you unless you prefer
otherwise.

How Leaf links devices, protects a library and talks over the network is described in
[docs/security.md](docs/security.md).
