#!/bin/bash
# Run only on the ephemeral macOS Actions runner, after compilation.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${RUNNER_TEMP:?}" "${MACOS_CERT_P12:?Missing certificate}" "${MACOS_CERT_PASSWORD:?Missing certificate password}"
umask 077
temp=$(mktemp -d "$RUNNER_TEMP/playbox-sign.XXXXXX")
keychain="$temp/build.keychain-db"
keypass=$(openssl rand -hex 32)
original=()
while IFS= read -r path; do
    original+=("$path")
done < <(security list-keychains -d user | sed -E 's/^[[:space:]]*"([^"]+)"[[:space:]]*$/\1/')
cleanup() {
    security list-keychains -d user -s "${original[@]}" || true
    security delete-keychain "$keychain" 2>/dev/null || true
    rm -f "$temp/identity.p12"
}
trap cleanup EXIT
printf '%s' "$MACOS_CERT_P12" | tr -d '[:space:]' | /usr/bin/base64 -D > "$temp/identity.p12"
unset MACOS_CERT_P12
security create-keychain -p "$keypass" "$keychain"
security set-keychain-settings -lut 900 "$keychain"
security unlock-keychain -p "$keypass" "$keychain"
security list-keychains -d user -s "$keychain" "${original[@]}"
security import "$temp/identity.p12" -k "$keychain" -f pkcs12 -P "$MACOS_CERT_PASSWORD" \
    -T /usr/bin/codesign -T /usr/bin/security >/dev/null
unset MACOS_CERT_PASSWORD
rm -f "$temp/identity.p12"
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$keypass" "$keychain" >/dev/null
identity=$(security find-identity -v -p codesigning "$keychain" | awk '/"Developer ID Application:/ {print $2}')
if [[ ! "$identity" =~ ^[A-Fa-f0-9]{40}$ ]]; then
    echo "::error::Expected one valid Developer ID Application signing identity and private key in MACOS_CERT_P12."
    exit 1
fi
for bundle in dist/Playbox.component dist/Playbox.vst3; do
    codesign --force --keychain "$keychain" --sign "$identity" --options runtime --timestamp "$bundle"
    codesign --verify --strict --verbose "$bundle"
    details=$(codesign -dvvv "$bundle" 2>&1)
    grep -q '^Authority=Developer ID Application:' <<<"$details"
    grep -q '^Timestamp=' <<<"$details"
    grep -q 'flags=.*runtime' <<<"$details"
    echo "Verified Developer ID, hardened runtime and timestamp for $bundle"
done
