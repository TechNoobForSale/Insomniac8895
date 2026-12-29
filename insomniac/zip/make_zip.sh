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

# The kernel only unpacks LZ4. Without the lz4 program the build quietly packs
# the built-in start archive as gzip, and the phone restarts at the splash screen.
magic=$(od -A n -t x1 -N 4 "$top/usr/initramfs_data.cpio.lz4" | tr -d ' \n')
if [ "$magic" != 02214c18 ]; then
  echo "usr/initramfs_data.cpio.lz4 is not LZ4 (starts with $magic)."
  echo "Install lz4, delete usr/initramfs_data.cpio.lz4 and build again."
  exit 1
fi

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
