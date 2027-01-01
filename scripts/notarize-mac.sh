#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${RUNNER_TEMP:?}" "${NOTARY_APPLE_ID:?Missing Apple ID}" "${NOTARY_PASSWORD:?Missing app-specific password}"
team=$(codesign -dvvv dist/Playbox.component 2>&1 | sed -n 's/^TeamIdentifier=//p')
[[ "$team" =~ ^[A-Z0-9]{10}$ ]] || { echo "::error::Missing signing team"; exit 1; }
temp=$(mktemp -d "$RUNNER_TEMP/playbox-notary.XXXXXX")
ditto -c -k --keepParent dist "$temp/submission.zip"
auth=(--apple-id "$NOTARY_APPLE_ID" --password "$NOTARY_PASSWORD" --team-id "$team")
unset NOTARY_APPLE_ID NOTARY_PASSWORD
xcrun notarytool submit "$temp/submission.zip" "${auth[@]}" --wait --timeout 40m \
    --output-format json > "$temp/result.json"
status=$(plutil -extract status raw -o - "$temp/result.json")
submission=$(plutil -extract id raw -o - "$temp/result.json")
echo "Notarization status: $status ($submission)"
if [[ "$status" != Accepted ]]; then
    xcrun notarytool log "$submission" "${auth[@]}" "$temp/log.json"
    plutil -extract issues json -o - "$temp/log.json"
    exit 1
fi
unset auth
for bundle in dist/Playbox.component dist/Playbox.vst3; do
    xcrun stapler staple "$bundle"
    xcrun stapler validate "$bundle"
    codesign --verify --strict --verbose "$bundle"
done
ditto -c -k --keepParent dist Playbox-macOS-arm64.zip
# Validate what users will actually extract.
ditto -x -k Playbox-macOS-arm64.zip "$temp/verify"
for bundle in "$temp/verify/dist/Playbox.component" "$temp/verify/dist/Playbox.vst3"; do
    xcrun stapler validate "$bundle"
    codesign --verify --strict --verbose "$bundle"
    lipo "$bundle/Contents/MacOS/Playbox" -verify_arch arm64
done
