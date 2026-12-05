# Shared by the postinst script of the Debian package and the post-install script of the RPM;
# plain sh, and no percent sign anywhere in it: a spec file would read one as a macro.
#
# The folder the sealed personal libraries are kept in is made by install.sh since 1.0.1. An
# installation made before it, then upgraded with apt or dnf, never ran install.sh again, and
# the server cannot make the folder itself: its parent belongs to root. Every personal library
# was then refused with a 500. So the package makes it on upgrade, where install.sh would have.
#
# Only when nobody chose elsewhere (no LEAF_PERSONAL in the environment file), only beside the
# library as the server's own default reads it, and never over what is there: a folder that
# exists is left as it is, whoever owns it.
# Whether `$1` belongs to `$2` and nobody else can write in it. No percent sign: `stat -c` would
# need one.
held_by_alone() {
    [ -n "$(find "$1" -maxdepth 0 -user "$2" -not -perm /022)" ]
}

make_personal_folder() {
    env_file=${LEAF_ENV_FILE:-/etc/leaf/server.env}
    [ -r "$env_file" ] || return 0
    ! grep -q '^LEAF_PERSONAL=' "$env_file" || return 0
    library=$(sed -n 's/^LEAF_LIBRARY=//p' "$env_file" | tail -n 1 | sed -e 's/^"//' -e 's/"$//')
    # An absolute path with no escape in it: anything quoted harder than that is left to
    # install.sh, which knows how it wrote the file.
    case "$library" in
        /*) ;;
        *) return 0 ;;
    esac
    case "$library" in *\\*) return 0 ;; esac
    parent=$(dirname -- "$library")
    [ "$parent" != / ] && [ -d "$parent" ] || return 0
    # Root acts here, so the parent must be root's and out of everybody else's reach, as
    # install.sh insists it is: were it writable by the service, the service could put a link
    # named `personal` there between the check below and the chown, and root would give it
    # whatever the link points at. A parent that is not root's is one the service can make the
    # folder in by itself, or that install.sh has to settle.
    held_by_alone "$parent" root || return 0
    personal=$parent/personal
    [ ! -e "$personal" ] && [ ! -L "$personal" ] || return 0
    user=$(systemctl show -p User --value leaf-server.service 2>/dev/null || true)
    user=${user:-leaf}
    group=$(id -gn "$user" 2>/dev/null) || return 0
    # `mkdir` refuses a path that exists, a link included, so a race fails instead of following
    # it; `chown -h` changes what is at the path and never what a link would point to.
    mkdir -m 0700 -- "$personal" 2>/dev/null || return 0
    chown -h "$user:$group" "$personal" || true
}
