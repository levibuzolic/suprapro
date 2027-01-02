#!/usr/bin/env bash
# Build locally or pass only unsigned payloads and assets to an isolated release job.
set -euo pipefail
cd "$(dirname "$0")/.."
mode=local
case ${1:-} in
    --check|--stage|--prepared) mode=${1#--}; shift ;;
esac
kind=demo
if [[ ${1:-} == --live ]]; then kind=live; shift; fi
if [[ $# != 1 || ! $1 =~ ^[1-9][0-9]*$ ]]; then
    echo "Usage: $0 [--check|--stage|--prepared] [--live] <positive build sequence>" >&2
    exit 2
fi
seq=$1
if [[ $kind == live && $seq -lt 26 ]]; then
    echo "SupraPro with the new opening pages requires build sequence 26 or later." >&2
    exit 2
fi
python3 -B native/manager/test_package.py
out=build/manager
if [[ $kind == live ]]; then
    dest="$out/transfer-live-$seq"
    descriptor=live
    binary=suprapro-live
else
    dest="$out/transfer-$seq"
    descriptor=package
    binary=suprapro.so
fi
icon=icon.png
stage="build/stage/$kind"
if [[ $mode == local || $mode == prepared ]]; then
    if [[ $mode == prepared ]]; then
        key=${SUPRAPRO_RELEASE_KEY:?Prepared packages require an explicit key file}
    else
        key="$HOME/.local/share/SupraPro/signing/developer.pem"
    fi
    [[ -f "$key" ]] || { echo "Local SupraPro signing key missing" >&2; exit 1; }
    [[ ! -e "$dest" ]] || { echo "$dest already exists. Use a new sequence." >&2; exit 1; }
fi
mkdir -p "$out"
manager=$out/manager
ref=72193693a120409bcd68359314d6bdaf4d50f7f7 # v0.43.0
if [[ $mode == prepared ]]; then
    [[ -f "$stage/$binary" && -f "$stage/$icon" && -d "$stage/assets/licenses" ]] || exit 1
elif [[ $kind == live ]]; then
    SUPRAPRO_SEQUENCE="$seq" ./tools/build-manager.sh --live --check-gallery
else
    ./tools/build-manager.sh --check-gallery
fi
if [[ ! -d "$manager/.git" ]]; then git init -q "$manager"; fi
if ! git -C "$manager" rev-parse --verify HEAD >/dev/null 2>&1; then
    git -C "$manager" fetch --depth 1 https://github.com/NBTFoundry/manager.git "$ref"
    git -C "$manager" checkout -q --detach "$ref"
fi
# Export only the pinned tooling into a fresh directory.
work=$(mktemp -d "$out/package.XXXXXX")
trap 'rm -rf "$work"' EXIT
git -C "$manager" archive "$ref" tools | tar -x -C "$work"
if [[ $mode == prepared ]]; then
    cp -R "$stage/assets" "$work/"
    out=$stage
else
    sdk=$out/sdk
    tc="$sdk/toolchain/nbt-toolchain-1.3.0"
    licenses="$work/assets/licenses"
    mkdir -p "$licenses"
    cp LICENSE "$licenses/SupraPro.txt"
    cp "$out/OFL.txt" "$sdk/legal/NOTICE.txt" "$licenses/"
    cp "$sdk/LICENSE" "$licenses/SDK.txt"
    echo "NBTFoundry SDK sources https://github.com/NBTFoundry/sdk/tree/$(git -C "$sdk" rev-parse HEAD)" > "$licenses/source.txt"
    cp "$tc"/share/licenses/picolibc/COPYING.* "$licenses/"
    for lib in compiler-rt libcxx libcxxabi libunwind; do
        cp "$tc/share/licenses/llvm-project/$lib/LICENSE.TXT" "$licenses/$lib.txt"
    done
fi
mkdir "$work/send"
public="$work/send/SupraPro.pem"
version="$kind-$seq"
filename="SupraPro-$version.nbt"
if [[ $kind == live ]]; then
    version="build-$seq"
    filename="SupraPro-$seq.nbt"
fi
package="$work/send/$filename"
args=("@native/manager/$descriptor.args" --version "$version" --sequence "$seq"
      --assets "$work/assets" --icon "$PWD/$out/$icon" --output "$package" "$out/$binary")
python3 -B native/manager/preflight.py "$kind" "$seq" "$work/tools/package.py" "${args[@]}"
if [[ $mode == check ]]; then exit 0; fi
if [[ $mode == stage ]]; then
    mkdir -p build/stage
    mkdir "$stage"
    cp "$out/$binary" "$out/$icon" "$stage/"
    mv "$work/assets" "$stage/"
    exit 0
fi
openssl pkey -in "$key" -pubout -out "$public"
python3 -B "$work/tools/package.py" --key "$key" "${args[@]}"
python3 -B native/manager/verify.py "$package" "$public" "$out/$binary" "$out/$icon" "$seq" "$kind"
openssl pkey -pubin -in "$public" -outform DER | shasum -a 256 | cut -c1-16
mv "$work/send" "$dest"
echo "Transfer files: $dest"
