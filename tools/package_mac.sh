#!/usr/bin/env bash
#
# package_mac.sh — Build, code-sign, package, notarize and staple the
# Spatial Panner macOS installer (.pkg) containing the VST3 and AU plugins.
#
# Pipeline:
#   1. Configure + build a Release universal binary (arm64 + x86_64).
#   2. Deep-sign each plugin bundle with the Developer ID Application cert,
#      hardened runtime, entitlements and a secure timestamp.
#   3. Stage the bundles into their install layout and build a component pkg.
#   4. Wrap it in a distribution product and sign with the Developer ID
#      Installer cert.
#   5. Notarize the .pkg (notarytool) and staple the ticket.
#
# Notarization credentials: reuses the existing "pluginNotary" keychain profile
# from the Porc Chop installer (same team R3AXDV27PL) — nothing to set up.
# If you ever need to recreate it, the Apple ID MUST be the one enrolled in team
# R3AXDV27PL (Songyuan Shi), not a different account, or notarytool returns 401:
#   xcrun notarytool store-credentials "pluginNotary" \
#       --apple-id "<team-R3AXDV27PL-apple-id>" --team-id "R3AXDV27PL" \
#       --password "<app-specific-password>"
#
# Usage:
#   tools/package_mac.sh                 # full pipeline incl. notarization
#   SKIP_NOTARIZE=1 tools/package_mac.sh # sign + build pkg only
#
set -euo pipefail

# ---- Configuration ---------------------------------------------------------
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${PROJECT_ROOT}/build-release"
STAGE_DIR="${PROJECT_ROOT}/build-release/pkg-stage"
OUT_DIR="${PROJECT_ROOT}/dist"

PRODUCT_NAME="Spatial Panner"
BUNDLE_ID="com.chaoticinstruments.spatialpanner"
TEAM_ID="R3AXDV27PL"

# Signing identities (override via env if the cert names ever change).
APP_IDENTITY="${APP_IDENTITY:-Developer ID Application: Songyuan Shi (${TEAM_ID})}"
INSTALLER_IDENTITY="${INSTALLER_IDENTITY:-Developer ID Installer: Songyuan Shi (${TEAM_ID})}"
# Reuses the existing keychain profile from the Porc Chop installer setup —
# same Apple Developer team (R3AXDV27PL), already validated. No need to store
# new credentials.
NOTARY_PROFILE="${NOTARY_PROFILE:-pluginNotary}"

ENTITLEMENTS="${PROJECT_ROOT}/packaging/entitlements.plist"

# Version comes from the CMake project() call, single source of truth.
VERSION="$(sed -n 's/^project(SpatialPanner VERSION \([0-9.]*\).*/\1/p' "${PROJECT_ROOT}/CMakeLists.txt")"
VERSION="${VERSION:-0.0.0}"

PKG_OUT="${OUT_DIR}/SpatialPanner-${VERSION}.pkg"

echo "==> Spatial Panner packaging  (version ${VERSION}, team ${TEAM_ID})"

# ---- 0. Preflight ----------------------------------------------------------
security find-identity -v -p codesigning | grep -qF "${APP_IDENTITY}" \
    || { echo "ERROR: application signing identity not found: ${APP_IDENTITY}"; exit 1; }
security find-identity -v | grep -qF "${INSTALLER_IDENTITY}" \
    || { echo "ERROR: installer signing identity not found: ${INSTALLER_IDENTITY}"; exit 1; }

# ---- 1. Configure + build (Release, universal) -----------------------------
echo "==> Configuring Release build"
cmake -S "${PROJECT_ROOT}" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
    -DSPATIALPANNER_BUILD_TESTS=OFF

echo "==> Building VST3 + AU"
cmake --build "${BUILD_DIR}" --config Release --parallel \
    --target SpatialPanner_VST3 SpatialPanner_AU

VST3_SRC="${BUILD_DIR}/SpatialPanner_artefacts/Release/VST3/${PRODUCT_NAME}.vst3"
AU_SRC="${BUILD_DIR}/SpatialPanner_artefacts/Release/AU/${PRODUCT_NAME}.component"
# JUCE omits the Release/ segment on single-config generators; fall back.
[ -d "${VST3_SRC}" ] || VST3_SRC="${BUILD_DIR}/SpatialPanner_artefacts/VST3/${PRODUCT_NAME}.vst3"
[ -d "${AU_SRC}" ]   || AU_SRC="${BUILD_DIR}/SpatialPanner_artefacts/AU/${PRODUCT_NAME}.component"
[ -d "${VST3_SRC}" ] || { echo "ERROR: VST3 not found after build"; exit 1; }
[ -d "${AU_SRC}" ]   || { echo "ERROR: AU component not found after build"; exit 1; }

# ---- 2. Code-sign the plugin bundles ---------------------------------------
sign_bundle() {
    local bundle="$1"
    echo "==> Signing $(basename "${bundle}")"
    codesign --force --deep --timestamp \
        --options runtime \
        --entitlements "${ENTITLEMENTS}" \
        --sign "${APP_IDENTITY}" \
        "${bundle}"
    codesign --verify --strict --verbose=2 "${bundle}"
}
sign_bundle "${VST3_SRC}"
sign_bundle "${AU_SRC}"

# ---- 3. Stage install layout + build component pkg -------------------------
echo "==> Staging install layout"
rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}/Library/Audio/Plug-Ins/VST3" \
         "${STAGE_DIR}/Library/Audio/Plug-Ins/Components"
cp -R "${VST3_SRC}" "${STAGE_DIR}/Library/Audio/Plug-Ins/VST3/"
cp -R "${AU_SRC}"   "${STAGE_DIR}/Library/Audio/Plug-Ins/Components/"

mkdir -p "${OUT_DIR}"
COMPONENT_PKG="${BUILD_DIR}/SpatialPanner-component.pkg"

echo "==> pkgbuild"
pkgbuild \
    --root "${STAGE_DIR}" \
    --identifier "${BUNDLE_ID}.pkg" \
    --version "${VERSION}" \
    --install-location "/" \
    "${COMPONENT_PKG}"

# ---- 4. productbuild + sign with installer cert ----------------------------
DIST_XML="${BUILD_DIR}/distribution.xml"
cat > "${DIST_XML}" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
    <title>${PRODUCT_NAME} ${VERSION}</title>
    <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true"/>
    <choices-outline>
        <line choice="default"/>
    </choices-outline>
    <choice id="default" title="${PRODUCT_NAME}">
        <pkg-ref id="${BUNDLE_ID}.pkg"/>
    </choice>
    <pkg-ref id="${BUNDLE_ID}.pkg" version="${VERSION}" onConclusion="none">SpatialPanner-component.pkg</pkg-ref>
</installer-gui-script>
EOF

echo "==> productbuild + installer signing"
productbuild \
    --distribution "${DIST_XML}" \
    --package-path "${BUILD_DIR}" \
    --sign "${INSTALLER_IDENTITY}" \
    --timestamp \
    "${PKG_OUT}"

pkgutil --check-signature "${PKG_OUT}"

# ---- 5. Notarize + staple --------------------------------------------------
if [ "${SKIP_NOTARIZE:-0}" = "1" ]; then
    echo "==> SKIP_NOTARIZE=1 set — skipping notarization."
    echo "==> Signed (un-notarized) installer: ${PKG_OUT}"
    exit 0
fi

if ! xcrun notarytool history --keychain-profile "${NOTARY_PROFILE}" >/dev/null 2>&1; then
    cat <<EOF
ERROR: notarytool credentials profile "${NOTARY_PROFILE}" not found.
Create it once (interactively), then re-run this script:

  xcrun notarytool store-credentials "${NOTARY_PROFILE}" \\
      --apple-id "<your-apple-id-email>" --team-id "${TEAM_ID}" \\
      --password "<app-specific-password>"

Or run with SKIP_NOTARIZE=1 to produce a signed-but-un-notarized pkg.
EOF
    exit 1
fi

echo "==> Notarizing (this uploads to Apple and waits)"
xcrun notarytool submit "${PKG_OUT}" \
    --keychain-profile "${NOTARY_PROFILE}" \
    --wait

echo "==> Stapling"
xcrun stapler staple "${PKG_OUT}"
xcrun stapler validate "${PKG_OUT}"
spctl --assess --type install --verbose=2 "${PKG_OUT}" || true

echo ""
echo "==> DONE. Notarized installer ready:"
echo "    ${PKG_OUT}"
