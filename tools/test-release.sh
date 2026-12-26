#!/usr/bin/env bash
# Exercise release signing with a disposable identity and an isolated output tree.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
root=$PWD
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work"/{tools,native,build/manager}
cp tools/{package-manager,release}.sh "$work/tools/"
cp -R native/manager "$work/native/"
ln -s "$root/build/manager/manager" "$work/build/manager/manager"
cp -R build/stage "$work/build/"
cd "$work"
export SUPRAPRO_RELEASE_KEY="$work/disposable.pem"
openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -out "$SUPRAPRO_RELEASE_KEY" 2>/dev/null
if SUPRAPRO_SIGNER_SHA256=wrong ./tools/release.sh "$1"; then
    echo "Accepted a mismatched signer" >&2
    exit 1
fi
SUPRAPRO_SIGNER_SHA256=$(openssl pkey -in "$SUPRAPRO_RELEASE_KEY" -pubout -outform DER | shasum -a 256 | awk '{print $1}')
export SUPRAPRO_SIGNER_SHA256
./tools/release.sh "$1"
verify=build/manager/manager/build/nbt-verify
if [[ -x $verify ]]; then
    "$verify" "build/release/SupraPro-demo-$1.nbt" build/release/SupraPro.pem suprapro suprapro-evo-1
    "$verify" "build/release/SupraPro-live-$1.nbt" build/release/SupraPro.pem suprapro-live suprapro-live-evo-1
fi
cd build/release
[[ $(find . -type f | wc -l) -eq 4 ]]
shasum -a 256 -c SHA256SUMS
echo "Passed disposable signing check. Discarding packages and test key."
