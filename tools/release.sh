#!/usr/bin/env bash
# Sign staged Manager payloads only. No network publication or vehicle access.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
seq=${1:-}
[[ $seq =~ ^[1-9][0-9]{0,8}$ ]] && (( seq >= 13 )) || { echo 'Expected a sequence from 13 to 999999999' >&2; exit 2; }
[[ ! -e build/release ]] || { echo 'Release directory already exists' >&2; exit 1; }
: "${SUPRAPRO_RELEASE_KEY:?Missing signing key path}"
: "${SUPRAPRO_SIGNER_SHA256:?Missing expected public key fingerprint}"
cmp build/stage/demo/icon.png build/stage/live/icon.png
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
openssl pkey -in "$SUPRAPRO_RELEASE_KEY" -pubout -out "$work/SupraPro.pem"
fingerprint=$(openssl pkey -pubin -in "$work/SupraPro.pem" -outform DER | shasum -a 256 | awk '{print $1}')
[[ "$fingerprint" == "$SUPRAPRO_SIGNER_SHA256" ]] || { echo 'Unexpected release signer' >&2; exit 1; }
./tools/package-manager.sh --prepared "$seq"
./tools/package-manager.sh --prepared --live "$seq"
for folder in "build/manager/transfer-$seq" "build/manager/transfer-live-$seq"; do
    cmp "$work/SupraPro.pem" "$folder/SupraPro.pem"
    cp "$folder"/*.nbt "$work/"
done
(cd "$work" && shasum -a 256 SupraPro.pem ./*.nbt > SHA256SUMS && shasum -a 256 -c SHA256SUMS)
mkdir build/release
cp "$work"/{SupraPro.pem,SHA256SUMS} "$work"/*.nbt build/release/
printf 'Release signer SHA-256 %s\n' "$fingerprint"
