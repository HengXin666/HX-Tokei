#!/usr/bin/env bash
# Installs, updates and rolls back HX-Tokei from its GitHub Release (the CI artifact); nothing is built here.
# The swap itself is HX-UI-Qt's packaging/hx-appimage-install.sh, downloaded from the same release and checked against
# its SHA256SUMS:
#   ~/Apps/HX-Tokei-<ver>-<arch>.AppImage          the release, after "<it> --self-test" passed (a failure changes nothing)
#   ~/Apps/HX-Tokei.AppImage                       symlink to it, switched with one rename
#   ~/Apps/.old/                                   the 3 builds it replaced and the swap record HX-Tokei.swap.json
# Around it, for HX-Tokei:
#   ~/.local/share/hx-tokei/hx-tokeid-launch       ExecStart of the unit: runs the daemon from an extracted copy of the
#                                                  AppImage the symlink points at (builds/<file name>/), not through
#                                                  FUSE, so switching the symlink is all a rollback needs
#   ~/.local/share/hx-tokei/hx-appimage-install.sh the shared script of the installed release (rollback, status)
#   ~/.local/bin/hx-tokei, hx_tokei_host           symlinks to ~/Apps/HX-Tokei.AppImage (AppRun picks by name)
#   KWin script hx-tokei                           kpackagetool6 install or upgrade, enabled in kwinrc; KWin is
#                                                  reconfigured only when the script or its kwinrc switch changed
#   ~/.config/systemd/user/hx-tokeid.service       daemon-reload only when the unit changed
#   <firefox>/native-messaging-hosts/hx_tokei_host.json    <firefox> is ~/.mozilla, or $XDG_CONFIG_HOME/mozilla when
#                                                  Firefox keeps its profile there; extension source in
#                                                  ~/.local/share/hx-tokei/firefox
# After a swap hx-tokeid is restarted and has --timeout seconds (default 60) to confirm it (it does once it serves
# org.hx.Tokei1); otherwise the previous build is put back and restarted. The daemon also rolls itself back when a
# new build starts twice without confirming. ~/.local/share/hx-tokei/tokei.db is never touched here.
# Usage:
#   install-appimage.sh [install] [--tag vX.Y.Z | --base URL] [--force] [--timeout S]
#   install-appimage.sh rollback          back to the build before the last swap (and restart hx-tokeid)
#   install-appimage.sh status
#   --base: a directory holding the release's files (SHA256SUMS, the AppImage, hx-appimage-install.sh), file:// works,
#   e.g. an unpacked CI artifact; default the latest release of HengXin666/HX-Tokei
# Environment: APPS_DIR (default ~/Apps), BIN_DIR (default ~/.local/bin), HX_SYSTEMCTL (default systemctl)
set -euo pipefail

REPO=HengXin666/HX-Tokei
APP=HX-Tokei
UNIT=hx-tokeid.service
APPS_DIR="${APPS_DIR:-${HOME}/Apps}"
BIN_DIR="${BIN_DIR:-${HOME}/.local/bin}"
SYSTEMCTL="${HX_SYSTEMCTL:-systemctl}"
DATA_HOME="${XDG_DATA_HOME:-${HOME}/.local/share}"
CONFIG_HOME="${XDG_CONFIG_HOME:-${HOME}/.config}"
LINK="${APPS_DIR}/${APP}.AppImage"
REC="${APPS_DIR}/.old/${APP}.swap.json"
OWN="${DATA_HOME}/hx-tokei"
LAUNCH="${OWN}/hx-tokeid-launch"
SHARED="${OWN}/hx-appimage-install.sh"
LEGACY_APP_DIR="${OWN}/app"
UNIT_DEST="${CONFIG_HOME}/systemd/user/${UNIT}"
KWIN_DEST="${DATA_HOME}/kwin/scripts/hx-tokei"
# a bare ~/.mozilla switches an XDG Firefox back to the legacy profile root, so never create it there
if [[ -d "${HOME}/.mozilla" || ! -d "${CONFIG_HOME}/mozilla" ]]; then
    HOST_DEST="${HOME}/.mozilla/native-messaging-hosts/hx_tokei_host.json"
else
    HOST_DEST="${CONFIG_HOME}/mozilla/native-messaging-hosts/hx_tokei_host.json"
fi
EXT_DEST="${OWN}/firefox"

log() { printf '\033[1m==> %s\033[0m\n' "$*"; }
warn() { echo "warning: $*" >&2; }
die() { echo "error: $*" >&2; exit 1; }
have() { command -v "$1" >/dev/null 2>&1; }
rec_get() { [[ -f "${REC}" ]] && sed -n "s/^ *\"$1\": \"\\(.*\\)\",\\{0,1\\}\$/\\1/p" "${REC}" | head -n1 || true; }
systemd_ok() { "${SYSTEMCTL}" --user show-environment >/dev/null 2>&1; }
shared() { APPS_DIR="${APPS_DIR}" HX_SYSTEMCTL="${SYSTEMCTL}" bash "$@"; }

cmd=install
case "${1:-}" in install | rollback | status) cmd="$1"; shift ;; esac
TAG="" BASE="" FORCE="" TIMEOUT=60
while (($#)); do
    case "$1" in
        --tag) TAG="${2:?}"; shift ;;
        --base) BASE="${2:?}"; shift ;;
        --force) FORCE=--force ;;
        --timeout) TIMEOUT="${2:?}"; shift ;;
        *) die "unknown argument $1 (see the header of $0)" ;;
    esac
    shift
done

case "${cmd}" in
    rollback)
        [[ -f "${SHARED}" ]] || die "no ${SHARED}: nothing was installed by this script yet"
        unit=()
        systemd_ok && unit=(--unit "${UNIT}")
        shared "${SHARED}" rollback --app "${APP}" "${unit[@]}"
        exit 0 ;;
    status)
        [[ -f "${SHARED}" ]] || die "no ${SHARED}: nothing was installed by this script yet"
        shared "${SHARED}" status --app "${APP}"
        exit 0 ;;
esac

for c in curl sha256sum; do have "${c}" || die "${c} not found"; done
if [[ -z "${BASE}" ]]; then
    if [[ -z "${TAG}" ]]; then
        TAG="$(curl -fsSL --retry 3 -o /dev/null -w '%{url_effective}' "https://github.com/${REPO}/releases/latest")" ||
            die "no release in ${REPO}"
        [[ "${TAG}" == */releases/tag/* ]] || die "${REPO} has no latest release"
        TAG="${TAG##*/releases/tag/}"
    fi
    BASE="https://github.com/${REPO}/releases/download/${TAG}"
fi

tmp="$(mktemp -d)"
trap 'rm -rf -- "${tmp}"' EXIT
log "hx-appimage-install.sh from ${BASE}"
curl -fsSL --retry 3 -o "${tmp}/SHA256SUMS" "${BASE}/SHA256SUMS" || die "no SHA256SUMS at ${BASE}"
curl -fsSL --retry 3 -o "${tmp}/hx-appimage-install.sh" "${BASE}/hx-appimage-install.sh" ||
    die "no hx-appimage-install.sh at ${BASE} (releases before 0.2.0 do not carry it)"
grep -E ' \*?hx-appimage-install\.sh$' "${tmp}/SHA256SUMS" > "${tmp}/expected" || die "SHA256SUMS does not list hx-appimage-install.sh"
(cd "${tmp}" && sha256sum -c --quiet expected) || die "hx-appimage-install.sh does not match SHA256SUMS; nothing changed"

# the self test runs the new AppImage; without FUSE it has to extract itself
have fusermount3 || have fusermount || export APPIMAGE_EXTRACT_AND_RUN=1
shared "${tmp}/hx-appimage-install.sh" install --app "${APP}" --base "${BASE}" --self-test ${FORCE}
img="$(readlink -f -- "${LINK}")"
swapped=""
[[ "$(rec_get state)" == pending && "$(readlink -f -- "$(rec_get installed)")" == "${img}" ]] && swapped=1
mkdir -p "${OWN}"
install -m 0755 "${tmp}/hx-appimage-install.sh" "${SHARED}.new" && mv -f -- "${SHARED}.new" "${SHARED}"

# roll back what is already switched when anything below fails before the daemon confirmed
undo() {
    [[ -n "${swapped}" ]] || return 0
    warn "putting the previous build back"
    shared "${SHARED}" rollback --app "${APP}" || true
}
trap 'rc=$?; ((rc == 0)) || undo; rm -rf -- "${tmp}"' EXIT

log "launcher -> ${LAUNCH}"
(cd "${tmp}" && "${img}" --appimage-extract 'usr/share/hx-tokei/packaging/hx-tokeid-launch' >/dev/null 2>&1) || true
[[ -f "${tmp}/squashfs-root/usr/share/hx-tokei/packaging/hx-tokeid-launch" ]] || die "no hx-tokeid-launch in ${img}"
install -m 0755 "${tmp}/squashfs-root/usr/share/hx-tokei/packaging/hx-tokeid-launch" "${LAUNCH}.new"
mv -f -- "${LAUNCH}.new" "${LAUNCH}"
build="$(APPS_DIR="${APPS_DIR}" "${LAUNCH}" --prepare)"
share="${build}/usr/share/hx-tokei"
[[ -f "${share}/kwin/hx-tokei/metadata.json" ]] || die "no usr/share/hx-tokei in ${img}"
echo "${build}"

log "CLI and Firefox host symlinks in ${BIN_DIR}"
mkdir -p "${BIN_DIR}"
for name in hx-tokei hx_tokei_host; do
    if [[ -e "${BIN_DIR}/${name}" && ! -L "${BIN_DIR}/${name}" ]]; then
        warn "replacing the native ${BIN_DIR}/${name} with a symlink to the AppImage"
    fi
    ln -sfn "${LINK}" "${BIN_DIR}/${name}"
done

log "KWin script hx-tokei"
if have kpackagetool6; then
    kwin_changed=""
    if ! kpackagetool6 --type KWin/Script --show hx-tokei >/dev/null 2>&1; then
        kpackagetool6 --type KWin/Script -i "${share}/kwin/hx-tokei"
        kwin_changed=1
    elif ! diff -rq "${share}/kwin/hx-tokei" "${KWIN_DEST}" >/dev/null 2>&1; then
        kpackagetool6 --type KWin/Script -u "${share}/kwin/hx-tokei"
        kwin_changed=1
    fi
    if have kwriteconfig6; then
        if [[ "$(kreadconfig6 --file kwinrc --group Plugins --key hx-tokeiEnabled 2>/dev/null)" != true ]]; then
            kwriteconfig6 --file kwinrc --group Plugins --key hx-tokeiEnabled true
            kwin_changed=1
        fi
    else
        warn "no kwriteconfig6: enable the script in System Settings > Window Management > KWin Scripts"
    fi
    if [[ -z "${kwin_changed}" ]]; then
        echo "unchanged, KWin left alone"
    elif have qdbus6; then
        qdbus6 org.kde.KWin /KWin reconfigure >/dev/null 2>&1 || warn "KWin not reachable; the script loads at next login"
    fi
else
    warn "no kpackagetool6 (not on Plasma?): KWin script not installed, the daemon gets no focus events"
fi

log "user unit -> ${UNIT_DEST}"
mkdir -p "$(dirname -- "${UNIT_DEST}")"
sed -e "s|@LAUNCH@|${LAUNCH}|" -e "s|@APPS_DIR@|${APPS_DIR}|" "${share}/packaging/hx-tokeid.service.in" > "${UNIT_DEST}.new"
grep -qxF "ExecStart=${LAUNCH}" "${UNIT_DEST}.new" || die "could not set ExecStart"
unit_changed=""
if cmp -s "${UNIT_DEST}.new" "${UNIT_DEST}"; then
    rm -f "${UNIT_DEST}.new"
else
    mv -f "${UNIT_DEST}.new" "${UNIT_DEST}"
    unit_changed=1
fi

log "Firefox native host -> ${HOST_DEST}"
mkdir -p "$(dirname -- "${HOST_DEST}")"
sed "s|@HOST_PATH@|${BIN_DIR}/hx_tokei_host|" "${share}/packaging/hx_tokei_host.json.in" > "${HOST_DEST}.new"
mv -f "${HOST_DEST}.new" "${HOST_DEST}"
if [[ "${HOST_DEST}" == "${CONFIG_HOME}"/* ]]; then
    warn "Firefox reads ${HOST_DEST%/*} from version 164; before that: sudo install -Dm644 ${HOST_DEST} /usr/lib/mozilla/native-messaging-hosts/hx_tokei_host.json"
fi
mkdir -p "${EXT_DEST}"
cp -f "${share}/firefox/"* "${EXT_DEST}/"
xpi=""
if have zip && [[ -x "${EXT_DEST}/build-xpi.sh" ]]; then
    xpi="$("${EXT_DEST}/build-xpi.sh" "${OWN}/hx-tokei.xpi")"
fi

if systemd_ok; then
    [[ -z "${unit_changed}" ]] || "${SYSTEMCTL}" --user daemon-reload
    "${SYSTEMCTL}" --user is-enabled -q "${UNIT}" || "${SYSTEMCTL}" --user enable --no-reload "${UNIT}"
    if [[ -n "${swapped}${unit_changed}" ]] || ! "${SYSTEMCTL}" --user is-active -q "${UNIT}"; then
        log "restart ${UNIT}${swapped:+, waiting up to ${TIMEOUT}s for it to confirm $(rec_get to)}"
        ok="" steady=0
        if "${SYSTEMCTL}" --user restart "${UNIT}"; then
            for ((i = 0; i < TIMEOUT; i++)); do
                sleep 1
                st="$("${SYSTEMCTL}" --user is-active "${UNIT}" 2>/dev/null || true)"
                [[ "${st}" == failed ]] && break
                if [[ "${st}" == active ]]; then steady=$((steady + 1)); else steady=0; fi
                if [[ -n "${swapped}" ]]; then
                    [[ "$(rec_get state)" == confirmed && "${st}" == active ]] && { ok=1; break; }
                elif ((steady >= 5)); then ok=1; break; fi
            done
        fi
        if [[ -z "${ok}" ]]; then
            if [[ -n "${swapped}" && -n "$(rec_get previous)" ]]; then
                swapped=""
                shared "${SHARED}" rollback --app "${APP}" --unit "${UNIT}" || true
                die "${UNIT} did not confirm $(rec_get to); the previous build is back (journalctl --user -u ${UNIT})"
            fi
            die "${UNIT} is not running (journalctl --user -u ${UNIT})"
        fi
        swapped=""
        echo "${UNIT} is up"
    fi
else
    swapped=""
    warn "no systemd user manager reachable: run 'systemctl --user daemon-reload && systemctl --user enable --now ${UNIT}' in the session"
fi

# builds/ copies of AppImages no longer kept, and the single extracted copy of releases before 0.2.0
APPS_DIR="${APPS_DIR}" "${LAUNCH}" --prune
rm -rf -- "${LEGACY_APP_DIR}"

cat <<EOF
installed $(basename "${img}"). back to the previous build: $0 rollback
  hx-tokei doctor        (${BIN_DIR} must be on PATH)
  Firefox extension (source in ${EXT_DEST}${xpi:+, unsigned xpi ${xpi}}): release Firefox refuses unsigned add-ons.
    sign it once as an unlisted add-on: web-ext sign --channel unlisted --source-dir ${EXT_DEST}
    or for a quick try: about:debugging -> This Firefox -> Load Temporary Add-on -> ${EXT_DEST}/manifest.json
EOF
