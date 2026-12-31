#!/usr/bin/env bash
# Builds dist/HX-Tokei-<version>-<arch>.AppImage, dist/hx-appimage-install.sh (HX-UI-Qt's, the pinned tag),
# dist/install-appimage.sh and dist/SHA256SUMS over all three: hx-tokeid and hx-tokei (Release) with their
# libraries (QtCore, QtDBus, QtNetwork, ICU, SQLite, wayland-client) deployed by linuxdeploy, packed by appimagetool. No Qt
# plugins: neither program links QtGui. AppRun picks the program (see packaging/AppRun). Also carried, under
# usr/share/hx-tokei, for packaging/install-appimage.sh: the default rules, the KWin script, the Firefox extension,
# the unit / native host templates, hx-tokeid-launch and hx-appimage-install.sh. Tools are pinned and sha256-checked
# (same releases as HX-Hako).
#
# Environment:
#   TOKEI_APPIMAGE_ARCH   x86_64 (default, the released asset) or aarch64 (local experiments only)
#   TOKEI_EXPECT_VERSION  fail unless project(VERSION) in CMakeLists.txt equals this (CI: from the tag)
#   BUILD_DIR, DIST_DIR   default build/appimage and dist
#   TOKEI_APPIMAGE_TOOLS  cache dir for the downloaded tools (default $BUILD_DIR/tools)
#   QMAKE                 qmake of the Qt to deploy (default: $QT_ROOT_DIR/bin/qmake, qmake6 or qmake)
#   TOKEI_APPDIR_ONLY=1   stop after the AppDir is deployed and checked (no appimagetool)
# shellcheck disable=SC2034  # pins are read through pick()
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd -- "${HERE}/.." && pwd)"

LINUXDEPLOY_VERSION=1-alpha-20251107-1
LINUXDEPLOY_SHA256_x86_64=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
LINUXDEPLOY_SHA256_aarch64=620095110d693282b8ebeb244a95b5e911cf8f65f76c88b4b47d16ae6346fcff
APPIMAGETOOL_VERSION=1.9.1
APPIMAGETOOL_SHA256_x86_64=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
APPIMAGETOOL_SHA256_aarch64=f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158

ARCH="${TOKEI_APPIMAGE_ARCH:-x86_64}"
case "${ARCH}" in x86_64 | aarch64) ;; *) echo "unsupported TOKEI_APPIMAGE_ARCH=${ARCH}" >&2; exit 2 ;; esac
BUILD_DIR="${BUILD_DIR:-${ROOT}/build/appimage}"
DIST_DIR="${DIST_DIR:-${ROOT}/dist}"
TOOLS="${TOKEI_APPIMAGE_TOOLS:-${BUILD_DIR}/tools}"
APPDIR="${BUILD_DIR}/AppDir"

log() { printf '\033[1m==> %s\033[0m\n' "$*"; }
die() { echo "error: $*" >&2; exit 1; }
pick() { local name="$1_${ARCH}"; printf '%s' "${!name}"; }

VERSION="$(sed -nE 's/^project\(hx-tokei VERSION ([0-9]+\.[0-9]+\.[0-9]+[^ )]*).*/\1/p' "${ROOT}/CMakeLists.txt")"
[[ -n "${VERSION}" ]] || die "could not read project(VERSION) from CMakeLists.txt"
if [[ -n "${TOKEI_EXPECT_VERSION:-}" && "${TOKEI_EXPECT_VERSION}" != "${VERSION}" ]]; then
    die "version mismatch: expected ${TOKEI_EXPECT_VERSION}, CMakeLists.txt says ${VERSION}"
fi
OUTPUT_NAME="HX-Tokei-${VERSION}-${ARCH}.AppImage"

fetch() {
    local url="$1" sum="$2" dest="$3"
    if [[ ! -f "${dest}" ]] || ! echo "${sum}  ${dest}" | sha256sum -c --status; then
        log "download ${url}"
        curl --fail --silent --show-error --location --retry 3 --output "${dest}.tmp" "${url}"
        mv "${dest}.tmp" "${dest}"
    fi
    echo "${sum}  ${dest}" | sha256sum -c --quiet || die "sha256 mismatch for ${url}"
}

find_qmake() {
    if [[ -n "${QMAKE:-}" ]]; then printf '%s' "${QMAKE}"; return; fi
    if [[ -n "${QT_ROOT_DIR:-}" && -x "${QT_ROOT_DIR}/bin/qmake" ]]; then printf '%s' "${QT_ROOT_DIR}/bin/qmake"; return; fi
    command -v qmake6 || command -v qmake || die "no qmake found; set QMAKE or QT_ROOT_DIR"
}

# every ELF resolves libQt6*/ICU/SQLite inside the AppDir through its rpath, and the shared data is in place
verify_appdir() {
    local f missing=0 out bad
    log "check AppDir"
    for f in usr/bin/hx-tokeid usr/bin/hx-tokei usr/lib/libQt6Core.so.6 usr/lib/libQt6DBus.so.6 \
        usr/share/hx-tokei/rules/default.json usr/share/hx-tokei/kwin/hx-tokei/metadata.json \
        usr/share/hx-tokei/kwin/hx-tokei/contents/code/main.js usr/share/hx-tokei/firefox/manifest.json \
        usr/share/hx-tokei/packaging/hx-tokeid.service.in usr/share/hx-tokei/packaging/hx_tokei_host.json.in \
        usr/share/hx-tokei/packaging/hx-tokeid-launch usr/share/hx-tokei/packaging/hx-appimage-install.sh; do
        if [[ ! -e "${APPDIR}/${f}" ]]; then echo "missing: ${f}" >&2; missing=1; fi
    done
    while IFS= read -r -d '' f; do
        file -b "${f}" | grep -q '^ELF' || continue
        out="$(env -u LD_LIBRARY_PATH ldd "${f}" 2>&1 || true)"
        if grep -q 'not found' <<<"${out}"; then
            echo "unresolved in ${f#"${APPDIR}"/}:" >&2; grep 'not found' <<<"${out}" >&2; missing=1
        fi
        bad="$(grep -E 'lib(Qt6|icu)[^ ]* => ' <<<"${out}" | grep -v -F "${APPDIR}/" || true)"
        if [[ -n "${bad}" ]]; then echo "resolves outside the AppDir in ${f#"${APPDIR}"/}:" >&2; echo "${bad}" >&2; missing=1; fi
    done < <(find "${APPDIR}/usr" -type f \( -name '*.so*' -o -path '*/usr/bin/*' \) -print0)
    [[ "${missing}" -eq 0 ]] || die "AppDir check failed"
    echo "AppDir ok: $(find "${APPDIR}/usr/lib" -name '*.so*' | wc -l) libs, $(du -sh "${APPDIR}" | cut -f1)"
}

main() {
    mkdir -p "${BUILD_DIR}" "${DIST_DIR}" "${TOOLS}"
    rm -rf "${APPDIR}"

    log "linuxdeploy ${LINUXDEPLOY_VERSION}, appimagetool ${APPIMAGETOOL_VERSION}"
    local ld="${TOOLS}/linuxdeploy-${ARCH}.AppImage" ait="${TOOLS}/appimagetool-${ARCH}.AppImage"
    fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/${LINUXDEPLOY_VERSION}/linuxdeploy-${ARCH}.AppImage" \
        "$(pick LINUXDEPLOY_SHA256)" "${ld}"
    fetch "https://github.com/AppImage/appimagetool/releases/download/${APPIMAGETOOL_VERSION}/appimagetool-${ARCH}.AppImage" \
        "$(pick APPIMAGETOOL_SHA256)" "${ait}"
    chmod +x "${ld}" "${ait}"

    local qmake qt_prefix qt_libs
    qmake="$(find_qmake)"
    qt_prefix="$("${qmake}" -query QT_INSTALL_PREFIX)"
    qt_libs="$("${qmake}" -query QT_INSTALL_LIBS)"

    log "hx-tokei ${VERSION} (Release) against Qt $("${qmake}" -query QT_VERSION)"
    cmake -S "${ROOT}" -B "${BUILD_DIR}/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DHX_TOKEI_TESTS=OFF \
        -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_PREFIX_PATH="${qt_prefix}"
    # idle detection is half the point of the daemon: refuse to ship without it
    grep -q 'HX_TOKEI_HAVE_WAYLAND' "${BUILD_DIR}/build/build.ninja" || die "built without wayland-client (ext-idle-notify-v1)"
    cmake --build "${BUILD_DIR}/build"
    DESTDIR="${APPDIR}" cmake --install "${BUILD_DIR}/build"

    log "AppDir: KWin script, Firefox extension, templates"
    local share="${APPDIR}/usr/share/hx-tokei"
    mkdir -p "${share}/kwin" "${share}/packaging"
    cp -r "${ROOT}/kwin/hx-tokei" "${share}/kwin/hx-tokei"
    cp -r "${ROOT}/browser/firefox" "${share}/firefox"
    rm -f "${share}/firefox"/*.xpi
    cp "${HERE}/hx-tokeid.service.in" "${HERE}/hx_tokei_host.json.in" "${share}/packaging/"
    echo "hx-tokei ${VERSION} $(git -C "${ROOT}" describe --always --dirty 2>/dev/null || echo unknown)" > "${share}/bundle.txt"

    log "linuxdeploy (libraries of hx-tokeid and hx-tokei)"
    (
        cd "${BUILD_DIR}"
        export APPIMAGE_EXTRACT_AND_RUN=1 # CI runners have no FUSE
        export ARCH VERSION
        export LD_LIBRARY_PATH="${qt_libs}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
        "${ld}" --appdir "${APPDIR}" \
            --executable "${APPDIR}/usr/bin/hx-tokeid" \
            --executable "${APPDIR}/usr/bin/hx-tokei" \
            --desktop-file "${HERE}/hx-tokei.desktop" \
            --icon-file "${HERE}/hx-tokei.svg" \
            --custom-apprun "${HERE}/AppRun"
    )
    verify_appdir

    if [[ "${TOKEI_APPDIR_ONLY:-0}" == 1 ]]; then
        log "done (AppDir only): ${APPDIR}"
        return
    fi
    log "appimagetool -> ${OUTPUT_NAME}"
    APPIMAGE_EXTRACT_AND_RUN=1 ARCH="${ARCH}" "${ait}" --no-appstream "${APPDIR}" "${BUILD_DIR}/${OUTPUT_NAME}"
    mv -f "${BUILD_DIR}/${OUTPUT_NAME}" "${DIST_DIR}/${OUTPUT_NAME}"
    install -m 0755 "${APPDIR}/usr/share/hx-tokei/packaging/hx-appimage-install.sh" "${DIST_DIR}/hx-appimage-install.sh"
    install -m 0755 "${HERE}/install-appimage.sh" "${DIST_DIR}/install-appimage.sh"
    (cd "${DIST_DIR}" && sha256sum "${OUTPUT_NAME}" hx-appimage-install.sh install-appimage.sh > SHA256SUMS)
    log "done: ${DIST_DIR}/${OUTPUT_NAME}"
    cat "${DIST_DIR}/SHA256SUMS"
}

main "$@"
