/* SPDX-License-Identifier: GPL-2.0 */
/*
 * BPI-R4 Pro 8X DSM port: bootmenu entries that boot DSM through the
 * compiled-in default environment (board/mediatek/mt7988/r4pro-dsm.env).
 * Entry 0 is the menu default (cmd/bootmenu.c: "Default menu entry is always
 * first"). The commands are env scripts, so their behaviour can be changed
 * with setenv/saveenv without a new FIP. Shared with the QEMU test bed
 * (board/emulation/qemu-arm/qemu-dsm-menu.c).
 */

#ifndef _BOOTMENU_DSM_H_
#define _BOOTMENU_DSM_H_

#define MTK_BOOTMENU_DSM_ENTRIES				\
	{							\
		.desc = "Boot DSM (Default)",			\
		.cmd = "run dsm_menu_local"			\
	},							\
	{							\
		.desc = "Boot DSM (TFTP kernel)",		\
		.cmd = "run dsm_menu_tftp"			\
	},							\
	{							\
		.desc = "DSM rdinit shell (read-only)",		\
		.cmd = "run dsm_menu_shell"			\
	},

#endif /* _BOOTMENU_DSM_H_ */
