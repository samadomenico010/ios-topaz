#!/bin/bash
# Build the shim and wrap it in a legacy (v0/v1) boot.img for the SLA-L02 aboot.
# The DTB and the vendor ramdisk come from vendor_boot of the active slot;
# loader.c finds our payload behind the vendor ramdisk.
set -euo pipefail
cd "$(dirname "$0")"
CC=aarch64-linux-gnu-gcc
OBJCOPY=aarch64-linux-gnu-objcopy
CFLAGS="-O2 -ffreestanding -nostdlib -fno-pic -mgeneral-regs-only -mstrict-align -fno-stack-protector -Wall -Wextra"
mkdir -p out
for f in start.S shim.c console.c mmu.c fdt.c loader.c ufs.c; do
	$CC $CFLAGS -c $f -o out/${f%.*}.o
done
# The image runs wherever ABL puts it with no relocation pass: only the
# header's image_size (start.o, linked at 0) may be an absolute address.
abs=$(aarch64-linux-gnu-readelf -r out/shim.o out/console.o out/mmu.o out/fdt.o out/loader.o out/ufs.o | grep -c ABS64 || true)
[ "$abs" = 0 ] || { echo "error: $abs absolute relocations in C objects" >&2; exit 1; }
$CC $CFLAGS -static -T shim.ld -Wl,--build-id=none -Wl,--no-warn-rwx-segments -Wl,-N \
	out/start.o out/shim.o out/console.o out/mmu.o out/fdt.o out/loader.o out/ufs.o -o out/shim.elf
$OBJCOPY -O binary out/shim.elf out/Image
# ABL copies the file; pad to image_size so .bss/stacks exist as zeroed bytes.
size=$((16#$(aarch64-linux-gnu-nm out/shim.elf | awk '$3=="_end"{print $1}')))
truncate -s "$size" out/Image
# Ramdisk: an xnu payload (tools/mkpayload.py) if given as $1, else an empty
# newc cpio (ABL dislikes a zero-size ramdisk on some builds) -> diagnostics.
if [ -n "${1:-}" ]; then
	# topaz ABL drops the v4 boot ramdisk: append the payload to the Image at
	# the first 4K boundary after _end (loader.c) and grow image_size.
	truncate -s $(( (size + 0xfff) & ~0xfff )) out/Image
	cat "$1" >> out/Image
	python3 -c 'import os,struct,sys; f=open(sys.argv[1],"r+b"); f.seek(16); f.write(struct.pack("<Q", os.path.getsize(sys.argv[1])))' out/Image
	(cd out && rm -rf rd && mkdir rd && cd rd && find . | cpio -o -H newc --quiet | gzip -9 > ../ramdisk.bin)
else
	(cd out && rm -rf rd && mkdir rd && cd rd && find . | cpio -o -H newc --quiet | gzip -9 > ../ramdisk.bin)
fi
# lk2nd refuses `fastboot boot` with "dtb not found" unless the boot image
# header carries a QCDT (copy_dtb() path). Reuse the QCDT built by our lk2nd
# build; it contains the SLA control DTB with msm-id 303 / board-id 0x1fb0.
SLA_QCDT="${SLA_QCDT:-/home/domy/Projects/hackios-sla/out/sla-qcdt.img}"

# SLA-L02: legacy boot-image header with the parameters from BoardConfig.mk
# (base 0x80000000, page 2048, kernel offset 0x8000, ramdisk offset 0x01000000,
#  tags offset 0x00000100) -- the 2017 aboot rejects v4 images.
MKBOOTIMG="${MKBOOTIMG:-python3 /home/domy/Projects/hackios-sla/repos/lk2nd/lk2nd/scripts/mkbootimg}"
$MKBOOTIMG --header_version 0 --base 0x80000000 --pagesize 2048 \
	--kernel_offset 0x00008000 --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
	--kernel out/Image --ramdisk out/ramdisk.bin --qcdt "$SLA_QCDT" \
	--cmdline "console=null" -o out/shim-boot.img
# Host render of the console layout.
gcc -O1 -Wall -o out/host_test console.c host_test.c && ./out/host_test
ls -l out/Image out/shim-boot.img
