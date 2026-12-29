#!/bin/bash
# Packs a build into a flashable AnyKernel3 zip.
# usage: make_zip.sh <AnyKernel3 folder> <version> <output.zip>
# Run it from the root of the kernel source after "make Image dtbs".
set -e
ak=$1 ver=$2 out=$(realpath -m "$3")
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

mkdir -p "$tmp/z"
cp -r "$ak/META-INF" "$ak/LICENSE" "$tmp/z/"
mkdir -p "$tmp/z/tools" "$tmp/z/ramdisk" "$tmp/z/patch" "$tmp/z/modules"
cp "$ak"/tools/{ak3-core.sh,busybox,magiskboot} "$tmp/z/tools/"
sed "s/@VERSION@/$ver/" "$here/anykernel.sh" > "$tmp/z/anykernel.sh"
cp "$top/arch/arm64/boot/Image" "$tmp/z/Image"
"$top/tools/dtbtool" -o "$tmp/z/dt" "$top/arch/arm64/boot/dts/exynos/" > /dev/null
rm -f "$out"
(cd "$tmp/z" && zip -q -r9 "$out" .)
ls -l "$out"
