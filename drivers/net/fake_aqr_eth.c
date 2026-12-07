// SPDX-License-Identifier: GPL-2.0+
/*
 * TEST ONLY: an Ethernet device with an emulated Aquantia AQR113C on a slow
 * MDIO bus, to try background firmware upload under QEMU.
 *
 * The real aquantia PHY driver runs against the emulated registers. Each MDIO
 * access takes CONFIG_FAKE_AQR_MDIO_US microseconds and polls with udelay(),
 * as the MediaTek MDIO does with wait_for_bit.
 */

#include <command.h>
#include <dm.h>
#include <malloc.h>
#include <miiphy.h>
#include <net.h>
#include <phy.h>
#include <time.h>
#include <uthread.h>
#include <asm/byteorder.h>
#include <asm/io.h>
#include <linux/delay.h>
#include <linux/mdio.h>
#include <u-boot/crc.h>

#define FAKE_FW_ADDR	0x50000000	/* firmware image, put there by QEMU */
#define FAKE_FW_SIZE	0x4ffffff0	/* u32: its size */

struct fake_aqr {
	struct mii_dev *bus;
	struct phy_device *phydev;
	u16 crc;
	u16 msw, lsw;
	u16 up;
	u32 words;
	bool fw_running;
	ulong t_run;		/* ms when the firmware was started */
	ulong n_access;
};

static struct fake_aqr *fake;
static struct uthread_mutex fake_lock __maybe_unused = UTHREAD_MUTEX_INITIALIZER;

static void fake_mdio_delay(struct fake_aqr *f)
{
	ulong t0;

	uthread_mutex_lock(&fake_lock);
	t0 = timer_get_us();
	while (timer_get_us() - t0 < CONFIG_FAKE_AQR_MDIO_US)
		udelay(1);
	f->n_access++;
	uthread_mutex_unlock(&fake_lock);
}

static int fake_mdio_read(struct mii_dev *bus, int addr, int devad, int reg)
{
	struct fake_aqr *f = bus->priv;

	fake_mdio_delay(f);

	if (reg == MII_PHYSID1)
		return 0x31c3;
	if (reg == MII_PHYSID2)
		return 0x1c12;
	if (devad != MDIO_MMD_VEND1)
		return 0;

	switch (reg) {
	case 0x0020:	/* firmware id */
		return f->fw_running ? 0x0505 : 0;
	case 0x0201:	/* mailbox crc */
		return f->crc;
	case 0xc001:
		return f->up;
	case 0xc885:
		return 0x10;
	case 0xcc00:	/* system ready */
		return 0x40;
	}

	return 0;
}

static int fake_mdio_write(struct mii_dev *bus, int addr, int devad, int reg,
			   u16 val)
{
	struct fake_aqr *f = bus->priv;
	u32 word;

	fake_mdio_delay(f);

	if (devad != MDIO_MMD_VEND1)
		return 0;

	switch (reg) {
	case 0x0200:	/* mailbox control */
		if (val & BIT(12)) {
			f->crc = 0;
		} else if ((val & (BIT(15) | BIT(14))) == (BIT(15) | BIT(14))) {
			word = cpu_to_be32(f->msw << 16 | f->lsw);
			f->crc = crc16_ccitt(f->crc, (u8 *)&word, 4);
			f->words++;
		}
		break;
	case 0x0204:
		f->msw = val;
		break;
	case 0x0205:
		f->lsw = val;
		break;
	case 0xc001:	/* processor control */
		if ((val & BIT(0)) && !(f->up & BIT(0))) {
			/* stalled for a new upload */
			f->fw_running = false;
			f->words = 0;
		}
		/* stall released: the firmware runs if one was loaded */
		if (!(val & BIT(0)) && (f->up & BIT(0)) && f->words) {
			f->fw_running = true;
			f->t_run = get_timer(0);
		}
		f->up = val;
		break;
	}

	return 0;
}

/* Replaces the weak function of the aquantia driver */
int aquantia_read_fw(struct phy_device *phydev, u8 **fw_addr, size_t *fw_length)
{
	*fw_addr = (u8 *)FAKE_FW_ADDR;
	*fw_length = readl(FAKE_FW_SIZE);
	if (!*fw_length || *fw_length > 0x100000)
		return -ENOENT;

	return 0;
}

static int fake_aqr_start(struct udevice *dev)
{
	struct fake_aqr *f = dev_get_priv(dev);
	ulong t0 = get_timer(0);
	int ret;

	ret = phy_defer_wait(f->phydev);
	printf("fake-aqr: network use at %lu ms, PHY usable after %lu ms more (ret %d, firmware %s)\n",
	       t0, get_timer(t0), ret, f->fw_running ? "running" : "NOT running");

	return -ENETDOWN;	/* there is no link to use */
}

static void fake_aqr_stop(struct udevice *dev)
{
}

static int fake_aqr_send(struct udevice *dev, void *packet, int length)
{
	return 0;
}

static int fake_aqr_recv(struct udevice *dev, int flags, uchar **packetp)
{
	return -EAGAIN;
}

static int fake_aqr_probe(struct udevice *dev)
{
	static const u8 mac[6] = { 0x02, 0x00, 0x00, 0xaa, 0x11, 0x3c };
	struct eth_pdata *pdata = dev_get_plat(dev);
	struct fake_aqr *f = dev_get_priv(dev);
	ulong t0 = get_timer(0);
	int ret;

	memcpy(pdata->enetaddr, mac, 6);

	f->bus = mdio_alloc();
	if (!f->bus)
		return -ENOMEM;
	f->bus->read = fake_mdio_read;
	f->bus->write = fake_mdio_write;
	f->bus->priv = f;
	strcpy(f->bus->name, "fake-aqr");
	ret = mdio_register(f->bus);
	if (ret)
		return ret;

	f->phydev = phy_connect(f->bus, 0, dev, PHY_INTERFACE_MODE_USXGMII);
	if (!f->phydev)
		return -ENODEV;
	fake = f;

	ret = phy_config(f->phydev);
	printf("\nfake-aqr: probe started at %lu ms, took %lu ms (ret %d)\n",
	       t0, get_timer(t0), ret);

	return 0;
}

static const struct eth_ops fake_aqr_ops = {
	.start = fake_aqr_start,
	.stop = fake_aqr_stop,
	.send = fake_aqr_send,
	.recv = fake_aqr_recv,
};

U_BOOT_DRIVER(fake_aqr_eth) = {
	.name = "fake_aqr_eth",
	.id = UCLASS_ETH,
	.probe = fake_aqr_probe,
	.ops = &fake_aqr_ops,
	.priv_auto = sizeof(struct fake_aqr),
	.plat_auto = sizeof(struct eth_pdata),
};

U_BOOT_DRVINFO(fake_aqr_eth) = {
	.name = "fake_aqr_eth",
};

static int do_fakeaqr(struct cmd_tbl *cmdtp, int flag, int argc,
		      char *const argv[])
{
	if (!fake)
		return CMD_RET_FAILURE;

	printf("fake-aqr: now %lu ms, %u of %u words uploaded, %lu MDIO accesses, processor %s, firmware %s",
	       get_timer(0), fake->words, readl(FAKE_FW_SIZE) / 4,
	       fake->n_access, fake->up & BIT(0) ? "stalled" : "released",
	       fake->fw_running ? "running" : "NOT running");
	if (fake->fw_running)
		printf(" since %lu ms", fake->t_run);
	printf("\n");

	return 0;
}

U_BOOT_CMD(fakeaqr, 1, 1, do_fakeaqr, "state of the emulated AQR113C", "");
