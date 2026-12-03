# The Leaf server as a container image, for a NAS or a server that runs containers.
#
# The binary is the static one (musl) every Linux gets, copied in for the architecture being
# built: nothing is compiled here, so the image holds the same program the packages do.
#
#   docker buildx build --platform linux/amd64,linux/arm64 -f packaging/docker/Dockerfile <dir>
#
# where <dir> holds leaf-server-amd64 and leaf-server-arm64, and licenses-amd64 and
# licenses-arm64: the licences of what each binary links (tools/crate_licenses.py, and musl's).
#
# Alpine rather than an empty image: the health check needs a client to ask /health with, and a
# shell to read the port from the settings. curl rather than busybox's wget, which can only name
# the server by its address: an IP sent as the TLS server name is refused by the server, and
# logged, every thirty seconds.
FROM alpine:3.22

RUN apk add --no-cache curl

ARG TARGETARCH

# A fixed account, so that the volumes can be given to it from the host (`chown 1000:1000`).
RUN adduser -D -H -u 1000 leaf \
    && mkdir -p /library /data \
    && chown leaf:leaf /library /data

COPY --chmod=0755 leaf-server-${TARGETARCH} /usr/bin/leaf-server
COPY licenses-${TARGETARCH} /usr/share/doc/leaf-server/licenses

# Two volumes: the library, the person's own files, and everything the server writes, which
# can be thrown away and rebuilt except the keys and the personal libraries under it. Each
# path is named, because the defaults put some of them beside the library, outside both.
ENV LEAF_LIBRARY=/library \
    LEAF_DB=/data/leaf.sqlite \
    LEAF_CACHE=/data/cache \
    LEAF_INBOX=/data/inbox \
    LEAF_DROP=/data/drop \
    LEAF_PERSONAL=/data/personal \
    LEAF_SEALED=/data/sealed \
    LEAF_HOST=0.0.0.0 \
    LEAF_PORT=8081

USER leaf
VOLUME ["/library", "/data"]
EXPOSE 8081

# Bound past the loopback, the server speaks only https, with its own certificate: the check
# asks it without verifying that certificate, which only a device that pinned it can, and by a
# name pointed at the loopback (`--resolve`), never by the address itself.
HEALTHCHECK --interval=30s --timeout=5s --start-period=20s \
    CMD curl -fsk -o /dev/null --resolve "leaf:${LEAF_PORT}:127.0.0.1" "https://leaf:${LEAF_PORT}/health" || exit 1

ENTRYPOINT ["leaf-server"]
CMD ["serve"]
