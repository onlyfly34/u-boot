// SPDX-License-Identifier: GPL-2.0
/*
 * QEMU test bed for the BPI-R4 Pro DSM port U-Boot: the MediaTek bootmenu
 * command (board/mediatek/common/cmd_mtkautoboot.c, compiled unchanged) with
 * the same DSM entries as the board's UBI bootmenu, so the compiled-in DSM
 * environment, its menu, countdown and "mtkautoboot repeat" can be exercised
 * on qemu_arm64. Board stand-ins replace the MTK-only entries.
 */

/* the MTK countdown options exist only under ARCH_MEDIATEK; same values as the board */
#define CONFIG_MEDIATEK_BOOTMENU_COUNTDOWN 1
#define CONFIG_MEDIATEK_BOOTMENU_DELAY 5
/* the DSM-port parts of cmd_mtkautoboot.c (repeat waits for a key, bootmenu_delay clamp) */
#define CONFIG_MTK_BOOTMENU_DSM_PORT 1

#include "../../mediatek/common/cmd_mtkautoboot.c"
#include "../../mediatek/common/bootmenu_dsm.h"

static const struct bootmenu_entry qemu_dsm_bootmenu_entries[] = {
	MTK_BOOTMENU_DSM_ENTRIES
	{
		.desc = "Startup system (OpenWrt, not on this board)",
		.cmd = "echo QEMU stand-in: mtkboardboot"
	},
	{
		.desc = "Upgrade ATF FIP",
		.cmd = "echo QEMU stand-in: mtkupgrade fip"
	},
};

void board_bootmenu_entries(const struct bootmenu_entry **menu, u32 *count)
{
	*menu = qemu_dsm_bootmenu_entries;
	*count = ARRAY_SIZE(qemu_dsm_bootmenu_entries);
}
