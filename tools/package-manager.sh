#!/usr/bin/env bash
# Private, local signing only. This script never provisions trust or sends files.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $# != 1 || ! $1 =~ ^[1-9][0-9]*$ ]]; then
    echo "Usage: $0 <positive build sequence>" >&2
    exit 2
fi
seq=$1
key="$HOME/.local/share/SupraPro/signing/developer.pem"
[[ -f "$key" ]] || { echo "Local SupraPro signing key missing" >&2; exit 1; }
out=build/manager
manager=$out/manager
ref=72193693a120409bcd68359314d6bdaf4d50f7f7 # v0.43.0
dest="$out/transfer-$seq"
[[ ! -e "$dest" ]] || { echo "$dest already exists. Use a new sequence." >&2; exit 1; }
./tools/build-manager.sh --check-gallery
if [[ ! -d "$manager/.git" ]]; then git init -q "$manager"; fi
if ! git -C "$manager" rev-parse --verify HEAD >/dev/null 2>&1; then
    git -C "$manager" fetch --depth 1 https://github.com/NBTFoundry/manager.git "$ref"
    git -C "$manager" checkout -q --detach "$ref"
fi
# Export only the pinned tooling into a fresh directory.
work=$(mktemp -d "$out/package.XXXXXX")
trap 'rm -rf "$work"' EXIT
git -C "$manager" archive "$ref" tools | tar -x -C "$work"
sdk=$out/sdk
tc="$sdk/toolchain/nbt-toolchain-1.3.0"
licenses="$work/assets/licenses"
mkdir -p "$licenses" "$work/send"
cp LICENSE "$licenses/SupraPro.txt"
cp "$out/OFL.txt" "$sdk/legal/NOTICE.txt" "$licenses/"
cp "$sdk/LICENSE" "$licenses/SDK.txt"
echo "NBTFoundry SDK sources https://github.com/NBTFoundry/sdk/tree/$(git -C "$sdk" rev-parse HEAD)" > "$licenses/source.txt"
cp "$tc"/share/licenses/picolibc/COPYING.* "$licenses/"
for lib in compiler-rt libcxx libcxxabi libunwind; do
    cp "$tc/share/licenses/llvm-project/$lib/LICENSE.TXT" "$licenses/$lib.txt"
done
public="$work/send/SupraPro.pem"
package="$work/send/SupraPro-demo-$seq.nbt"
openssl pkey -in "$key" -pubout -out "$public"
python3 -B "$work/tools/package.py" @native/manager/package.args --version "demo-$seq" --sequence "$seq" \
    --assets "$work/assets" --icon "$PWD/$out/icon.png" --key "$key" --output "$package" "$out/suprapro.so"
python3 native/manager/verify.py "$package" "$public" "$out/suprapro.so" "$out/icon.png" "$seq"
openssl pkey -pubin -in "$public" -outform DER | shasum -a 256 | cut -c1-16
mv "$work/send" "$dest"
echo "Transfer files: $dest"
