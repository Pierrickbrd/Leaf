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
    personal=$parent/personal
    [ ! -e "$personal" ] && [ ! -L "$personal" ] || return 0
    user=$(systemctl show -p User --value leaf-server.service 2>/dev/null || true)
    user=${user:-leaf}
    group=$(id -gn "$user" 2>/dev/null) || return 0
    install -d -m 0700 -o "$user" -g "$group" "$personal" || true
}
