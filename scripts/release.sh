#!/usr/bin/env bash
set -euo pipefail

# Each workflow run publishes the tested commit under its own stable tag.
tag="build-${GITHUB_RUN_NUMBER}-${GITHUB_SHA:0:7}"
files=(release/LayoutFix.exe release/dist/LayoutFix-Win11-x64.zip release/dist/SHA256SUMS.txt)
for file in "${files[@]}"; do test -s "$file"; done
(cd release/dist && sha256sum --check SHA256SUMS.txt --ignore-missing)
expected_exe=$(awk '{sub(/\r$/, "")} $2 == "LayoutFix.exe" {print $1}' release/dist/SHA256SUMS.txt)
test -n "$expected_exe"
test "$expected_exe" = "$(sha256sum release/LayoutFix.exe | cut -d ' ' -f 1)"
if [[ -f media/LayoutFix-demo.mp4 ]]; then files+=(media/LayoutFix-demo.mp4); fi

# A failed upload stays a draft. Retrying the same run finishes that draft.
if ! gh release view "$tag" --json isDraft > release-state.json; then
    gh release create "$tag" --target "$GITHUB_SHA" --draft         --title "LayoutFix · Build ${GITHUB_RUN_NUMBER}" --generate-notes
    gh release view "$tag" --json isDraft > release-state.json
fi
if [[ "$(jq -r .isDraft release-state.json)" == true ]]; then
    gh release upload "$tag" "${files[@]}" --clobber
    gh release view "$tag" --json assets > release-assets.json
    for file in "${files[@]}"; do
        name=$(basename "$file")
        size=$(stat -c %s "$file")
        jq -e --arg name "$name" --argjson size "$size"             '.assets | any(.name == $name and .size == $size and .state == "uploaded")'             release-assets.json > /dev/null
    done
    gh release edit "$tag" --draft=false --latest=false
fi

# This job is serialized. An older retry must not replace a newer download.
# List releases successfully before deciding whether a latest release exists.
gh release list --limit 100 --json tagName,isLatest > releases.json
latest=$(jq -r '[.[] | select(.isLatest) | .tagName][0] // ""' releases.json)
if [[ "$latest" =~ ^build-([0-9]+)- ]]; then
    if (( BASH_REMATCH[1] > GITHUB_RUN_NUMBER )); then
        echo "A newer build already owns the latest download."
        exit 0
    fi
fi
gh release edit "$tag" --latest
