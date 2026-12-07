# Security

How devices are linked and trusted, how a library is sealed, and how to put Leaf behind a proxy.

**A key per device, made by linking.** No accounts, no passwords, no sign-in screen: a
device is linked once, receives a random key of its own, and the server keeps only a digest
of it, compared in constant time. The key belongs in the application's keychain, never
compiled into it and never printed. What a device may do is decided by the profile
it sits on (see [Profiles](api.md#profiles)), not by its key. The keys of `LEAF_KEYS` keep working,
with the rights they were given, and read as the principal profile.

**Wrong keys are throttled.** Ten failures from one address and it is refused for fifteen
minutes, with `Retry-After` saying how long. Failures age out, so a device that gets it wrong
once a week never accumulates its way into a lockout. A key that works clears the slate.

**A silent connection is cut.** One that sends nothing, or a header that never ends, is closed
after ten seconds (and so is one kept alive and left idle); a request body may take as long as
it needs, but not stay still for more than thirty seconds. There is no cap on the number of
connections, on purpose: it would only move the denial to whoever fills it.

**An import receives volumes and images, nothing else.** A file announced to an import that is not a `.cbz`, a `.zip` or a cover image (`png`, `jpg`, `jpeg`, `webp`, `gif`, `tbn`) is refused when the import opens, before a byte is sent: whatever is received is installed in the library, and a page or a program would sit there beside the volumes. The drop folder never follows a link: a symbolic link in it is not a file of the drop.

**The right to import is also the right to rearrange what an import touches.** An import that
names a volume already in the library may rewrite it in place, rename the files it replaces, and
move a series into a universe (`POST /works/{id}/move` asks for `edit`, an import's `move` does
not): a profile ticked `import` without `edit` can therefore do a subset of what editing does, to
the works it imports onto. It cannot change a field of a record, which stays `edit`; and erasing
stays apart, with its own right, `delete`.

**The library is closed as soon as a device is linked, and stays closed.** Until then, on
the loopback, it answers without a key, so a machine that serves only itself needs no setup.
Revoking the last device does not open it again, and a key it does not know is refused even
while it is open. It is open only to a request addressed to a name of the machine
(`localhost`, `127.0.0.1`, `[::1]`): a web page in a browser here can make a name of its own
resolve to the loopback, and that name is what its requests carry. Off the loopback
it is never open: with no key and no device it answers only `/health` and the exchange of a
code, so that a first device can still be linked.

## Sealing the common library

`leaf-server library encrypt` does to the common library what a personal one is from the day it is
made: every file becomes an object that only a key reads, the index lives in memory only and is
built again at each opening, and what a reader keeps (positions, profiles, devices) stays in
`LEAF_DB`, which then says nothing of any title. Run it with the server **stopped**:

1. it draws the key, shows its **recovery key once** and asks for it back before it writes a byte;
2. it puts every file into `LEAF_SEALED`, reads each object back and compares it with its source by
   digest, and refuses to start when the disk could not hold both;
3. only then does the library count as sealed (`library.phase`: `clear`, `sealing`, `sealed`), the
   state file is scrubbed of the titles the index held, and the clear tree is **renamed to
   `<library>.clear`** — never deleted: removing it is yours, once you have looked.

It refuses to start while `LEAF_INBOX` holds anything: nothing reads that folder once the library is
sealed (the drop box then lives in `LEAF_SEALED/inbox`), so a half-sent upload left in it would stay
in the clear with nothing to say so. Empty it or move it, and run the command again.

A cut anywhere is resumed by running it again: it asks for the recovery key, keeps the objects
already there and checks them again. A server started on a library that is `sealing` refuses to run.

**What it asks of a server afterwards.** It starts with the library closed: `/health`, the
libraries, the profiles, the devices and linking answer, what reads the library answers `423`.
The first request of a device whose envelope opens it starts the opening — the journals put back,
the index built by a scan, `503` with `Retry-After` meanwhile, `/libraries` saying `opening`, and
`GET /scan` how far it is. A device linked **before** the library was sealed has no envelope (the
server keeps only a digest of a device's key, so an offline command cannot seal anything with it):
the first opening is by the recovery key, `POST /libraries/common/unlock`, typed on a device of the
principal profile and counted on the same brake as the household code. Once the library is open,
the first request of any device without an envelope gets one made with the key it has just
presented; from then on a restart needs nothing typed.

A key of `LEAF_KEYS`, and the open loopback of a server with no device, read the library only once a
device has opened it: until then they are answered `423`. The rename plan of a sealed library is
written to its sealed journal before the first step, and the journals again every two seconds when
they changed and when the server stops; rendered pages are kept in memory (`/dev/shm`) and removed at
the end. What a disk may still hold of the clear files — the free blocks of the volume they were
on — is not something a program can promise to erase: the clear tree being moved aside and not
deleted is the reason it is not pretended. Encrypting the volume itself is the only thing that
settles it.

**What revoking a device does and does not do.** Removing a device takes its envelope with it, so
it can no longer open the sealed library through the server or from a copy of `LEAF_DB`. The key
that seals the objects does not change: a device that had already opened the library has seen it,
and a copy of the objects it kept stays readable by it. `leaf-server library rotate` changes that
key.

## Changing the sealed library's key

`leaf-server library rotate`, with the server **stopped**, seals every object of the common library
again under a new key, drawn by the command. It is the one thing that ends what a revoked device
kept, and it is as long as `library encrypt` was: every file is read, sealed again and read back.

1. it asks for the **current** recovery key, shows a **new** one once and asks for it back before it
   writes a byte; the old one stops opening the library, so the paper it was written on is to be
   replaced;
2. it builds the new tree in `<LEAF_SEALED>.next` while the old one stays whole, compares every
   object by digest after writing it, and refuses to start when the disk could not hold both;
3. only then do the envelopes in `LEAF_DB` become the new ones — the devices' went with the old
   key — and the two folders are swapped. The old tree is **kept as `<LEAF_SEALED>.retired`**, never
   deleted: it still opens with the old recovery key, which is what a revoked device may still hold,
   so remove it yourself once you have looked at the library. A rotation does not begin while one is
   there.

A cut anywhere is resumed by running it again (it asks for the new key, and the old one only when the
copy was not finished); a server refuses to start while `<LEAF_SEALED>.next` exists. Afterwards the
library is closed as it was after `library encrypt`: a device opens it with the new recovery key
(`POST /libraries/common/unlock`) and every device is given an envelope again on its next request.

## Linking a device

On the machine that runs the server:

```bash
sudo leaf-server device add
```

It makes a code of eight characters, valid **ten minutes** and good **once**, and prints a
link for each address the server listens on, with the QR code of the first (`--qr LABEL`
draws another one):

```
leaf://192.0.2.10:8081/lier/ABCD-EFGH?empreinte=<64 hexadecimal characters>
```

Open the link on the device to link — click it, since the client registers `leaf://`, or
paste it into the client's own linking screen — or scan the QR code. The client takes the
whole link, never the code alone: the link also carries the address and the fingerprint. The device sends the code, gets its key
in return, and keeps it in the keychain; the code is spent. `--address URL` links to another
address this once, and `LEAF_PUBLIC_URL` (in `/etc/leaf/server.env`) is the one `device add`
uses when Leaf sits behind a proxy or a tunnel, where its own addresses are not the ones
devices type. For a server on the loopback, `leaf://` to a loopback address means plain http,
which is how a tunnel is linked.

Once linked, a device on the principal profile can link another: **Bond**, then « Relier un
autre appareil », draws a link and its QR code. The same tab renames the device, moves it to
another server, or unlinks it. Any other profile gets `403` from `POST /link/codes`,
`PATCH /device` and `DELETE /device`.

At most twenty codes wait to be used at once, ten for one device (each lives ten minutes): one more is a `429` from
`POST /link/codes`, until one is cancelled with `DELETE /link/codes/{id}` or expires.

**What sort of device it is.** A client says `desktop` or `phone` once, in the `kind` of its
link request, and the server keeps it for that device. A phone reads and keeps its own place,
renames itself and unlinks itself, sees the list of the other devices, and nothing else: it is refused importing, editing, erasing,
taking a whole volume out and removing or moving the other devices, even on the principal profile,
so a key taken out of a phone reads comics and does not choose what is written to the disk. It
may link another device, like any device on the principal profile, since someone with a phone
and no computer at hand must be able to; but the device a phone's code links is a phone, whatever
it says of itself when it links: otherwise a key taken out of a phone could make itself a
computer's, and write. A device linked before the word existed
has none yet: its client says it with the `X-Leaf-Kind` header, on every request until the
server has answered one, and then no more. The server keeps the first word and ignores the
others, and until then the device is held to nothing, so an update
does not shut a computer out of its own library. A word the server does not know counts as
`phone`, the narrower of the two. What the server holds is what the client declared: it stops
a lost phone, not a client written to lie at the moment it links.

**The link a device relays is the server's.** `POST /link/codes` answers it whole, built the
way `device add` builds it, from the one address the server knows another device can reach:

1. `LEAF_PUBLIC_URL`, whatever path the asking device takes to the server — a tunnel
   included. The server asks that address once, at start, which certificate it presents,
   and logs the answer: a public authority's pins nothing, Leaf's own is pinned, and
   anything else — or no answer — pins nothing either, so that the device trusts only what
   a public authority signed. A certificate of your own behind a proxy is pinned with
   `device add`, which shows it to you first;
2. otherwise one of the addresses it listens on past the loopback, the home network first
   and never a container's or a virtual machine's bridge, and the panel says the link works
   on the same network as the library;
3. otherwise none. A server on `127.0.0.1` with no public address is reached only from its
   own machine: the tab offers neither « Relier un autre appareil » nor « Délier cet
   appareil » — unlinking there would strand the client with no device able to link it
   back — and says « Cette bibliothèque n'est accessible que depuis cet ordinateur. »

The address the asking device uses is never the one in the link: on the server's own
machine it is the loopback, and through an SSH tunnel it is the tunnel's end, which no other
device can follow. A developer reaching a server through a tunnel, who wants to link a
second device through it, sets `LEAF_PUBLIC_URL` on the server to the address that device
types — `http://127.0.0.1:9000` for a tunnel on each machine — and restarts it, or makes
that one link from the server's terminal:

```bash
sudo leaf-server device add --address http://127.0.0.1:9000
```

```bash
sudo leaf-server device list              # devices, keys of LEAF_KEYS, waiting codes
sudo leaf-server device revoke "Laptop"   # a device by its name, or a waiting code
sudo leaf-server device enroll "Desktop" > key   # for the installer: the key on stdout
```

`revoke` takes effect on the device's next request: it comes back to the linking screen with
its sentence. `enroll` links a device at once and writes its key to its output, which must
not be a terminal — a key is never shown on a screen. These commands read
`/etc/leaf/server.env`, so they are run with `sudo`, and they open the index as the account
that owns its folder.

The client's sentences name no command: when a device forgot a library the server did not
hear about, or came in with a key from `LEAF_KEYS`, it asks the reader to see whoever
installed the library — and that person runs `device revoke` above, or removes the key from
`/etc/leaf/server.env` and restarts the service.

## What `/changes` shows

`GET /changes` answers with counters and nothing else: no title, no page, no name, nothing
that depends on what a profile may see. A profile's restriction therefore cannot leak through it
— a counter that moved says that something did, and what to ask for is then answered by the
requests that already enforce the restriction. It needs a key like every route, holds at most
one open request per device, and a request that outlives `wait` is answered, not dropped.

## The Android application's own update

The application asks the address `https://github.com/Pierrickbrd/Leaf/releases/latest` and reads
where GitHub redirects it, as the desktop one does; a redirect that does not lead to a release of
this project is ignored. It then downloads the release's `SHA256SUMS`, and the APK only if the
sums list it; a file whose sum differs, or that exceeds 300 MB, is deleted before the system's
installer is ever given it. The system asks the person once, and refuses an APK signed with another key
than the installed application's, whatever the sums say. The switch in Settings › About turns
the question off.

## https on the network

Anywhere but `127.0.0.1`, `localhost` and `::1`, Leaf speaks https and nothing else, with no
setting to turn it off: the key travels on every request, and on a home network it is
anyone's who listens. The first start there makes a self-signed certificate under `tls/`
beside `LEAF_DB` (`leaf.crt` and `leaf.key`, the key closed to everybody but its owner), and
`device add` writes its **fingerprint** — the SHA-256 of the certificate, 64 lowercase
hexadecimal characters — into every link.

The client pins that fingerprint when it links and compares it on every connection. There
is no « continue anyway » button on purpose: a certificate that changed is either a renewal
the device was not told about or someone standing in between, and the screen cannot tell
which, so it stops and says so. Link the device again from a fresh code to accept the new
certificate. Copying `tls/` to another machine keeps the fingerprint, and so keeps the links.

`LEAF_TLS_CERT` and `LEAF_TLS_KEY` name a certificate of your own instead.

## A proxy on another machine

A proxy on the same machine talks to Leaf over the loopback, in plain http, and needs nothing.
A proxy on **another** machine reaches Leaf off the loopback, so it speaks https to it and
must trust Leaf's certificate, which no public authority signed — and, since it checks the
name, a certificate that carries the address it dials. The generated certificate carries
`LEAF_HOST` (`0.0.0.0` is no address anyone dials), so set `LEAF_TLS_HOSTS` to the address or
name of the proxy's upstream **before the first start**; the certificate is made once, and
changing it later means removing `tls/` and linking the devices again. With Traefik, name
`leaf.crt` as a root of the transport the router uses:

```yaml
http:
  serversTransports:
    leaf:
      rootCAs:
        - /etc/traefik/leaf.crt        # a copy of tls/leaf.crt
      serverName: 192.0.2.10           # a name or address the certificate carries (LEAF_TLS_HOSTS)
  services:
    leaf:
      loadBalancer:
        serversTransport: leaf
        servers:
          - url: https://192.0.2.10:8081
```

Then set `LEAF_PUBLIC_URL` to the proxy's public address, so that the links carry it. When
that address answers with a certificate publicly signed, the link carries no fingerprint and
the client trusts the authorities it already knows; when it does not, `device add` shows the
fingerprint it found and asks you to check it is your proxy's.

**TLS, if nothing else provides it.** A reverse proxy with a certificate browsers already
trust is the better answer for a public hostname. Leaf's own certificate is for the
addresses of a private network, where the clients are yours and pin exactly one server. Two
PEM files and no keystore: the key is guarded by its mode — checked on every start, and
closed to everybody but its owner when it is not — rather than by a password to configure,
lose, or leave in an environment variable.

**Uploads have a ceiling**, malformed input answers `400` rather than `500`, and an
unforeseen failure answers `internal error` with the detail logged server-side — an exception
message can carry a path, a query, a piece of the schema.
