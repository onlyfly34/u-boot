#!/bin/sh
# mkdsmfit.sh <out.itb> <Image> <dtb> <rd.bin|-> <description>
# Kernel FIT for the U-Boot DSM boot flow (dsm-boot.env):
#   kernel-1  uncompressed arm64 Image, load/entry 0x46000000 (layout proven on the board)
#   fdt-1     load 0x45f00000
#   ramdisk-1 optional: the stock DSM rd, used only when the synoflash copy is missing/invalid
#   configurations: "dsm" = kernel-1 + fdt-1 (default; the rd is given to bootm separately)
#                   "dsm-rd" = kernel-1 + fdt-1 + ramdisk-1 (manual: bootm <addr>#dsm-rd)
# All images carry crc32 + sha1 hashes, which the boot flow verifies with iminfo.
# The FIT holds a DSM binary when a rd is given: private channels only.
set -eu
OUT=${1:?out.itb}; IMG=${2:?Image}; DTB=${3:?dtb}; RD=${4:?rd.bin or -}; DESC=${5:?description}
MKIMAGE=${MKIMAGE:-mkimage}
command -v "${MKIMAGE_DTC:-dtc}" >/dev/null || { echo "mkimage needs dtc in PATH (or MKIMAGE_DTC)" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/mkdsmfit.XXXXXX"); trap 'rm -rf "$W"' EXIT
cp "$IMG" "$W/Image"; cp "$DTB" "$W/fdt.dtb"
RDNODE=; RDCONF=
if [ "$RD" != - ]; then
	cp "$RD" "$W/rd.bin"
	RDNODE='ramdisk-1 { description = "DSM ramdisk (stock, fallback)"; data = /incbin/("rd.bin"); type = "ramdisk"; arch = "arm64"; os = "linux"; compression = "none"; hash-1 { algo = "crc32"; }; hash-2 { algo = "sha1"; }; };'
	RDCONF="dsm-rd { description = \"$DESC + stock ramdisk\"; kernel = \"kernel-1\"; fdt = \"fdt-1\"; ramdisk = \"ramdisk-1\"; };"
fi
cat > "$W/dsm.its" <<ITS
/dts-v1/;
/ {
	description = "$DESC";
	#address-cells = <1>;
	images {
		kernel-1 {
			description = "linux 5.10.55+ (Synology GPL, DSM port)";
			data = /incbin/("Image");
			type = "kernel"; arch = "arm64"; os = "linux"; compression = "none";
			load = <0x46000000>; entry = <0x46000000>;
			hash-1 { algo = "crc32"; }; hash-2 { algo = "sha1"; };
		};
		fdt-1 {
			description = "$(basename "$DTB")";
			data = /incbin/("fdt.dtb");
			type = "flat_dt"; arch = "arm64"; compression = "none";
			load = <0x45f00000>;
			hash-1 { algo = "crc32"; }; hash-2 { algo = "sha1"; };
		};
		$RDNODE
	};
	configurations {
		default = "dsm";
		dsm { description = "$DESC"; kernel = "kernel-1"; fdt = "fdt-1"; };
		$RDCONF
	};
};
ITS
(cd "$W" && "$MKIMAGE" -f dsm.its dsm.itb >/dev/null) || { echo "mkimage -f failed" >&2; exit 1; }
[ -s "$W/dsm.itb" ] || { echo "no FIT produced" >&2; exit 1; }
cp "$W/dsm.itb" "$OUT"
cp "$W/dsm.its" "${OUT%.itb}.its"
"$MKIMAGE" -l "$OUT"
