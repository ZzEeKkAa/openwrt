// SPDX-License-Identifier: GPL-2.0+
/* Tests of the AQR113C, the PHY of lan10g, in aquantia_main.c. run.sh appends
 * this file to it, because the driver table is private.
 */
#include <kunit/test.h>
#include "../phylib-internal.h"

/* The two registers with an autonegotiation bit for the side of the switch */
struct aqr_test {
	struct aqr107_priv priv;
	struct phy_device phydev;
	u16 usxgmii;	/* 4.c441 */
	u16 cfg_1g;	/* 1e.031c */
};

static u16 *aqr_test_reg(struct mii_bus *bus, int devad, int reg)
{
	struct aqr_test *t = bus->priv;

	if (devad == MDIO_MMD_PHYXS && reg == MDIO_PHYXS_VEND_PROV2)
		return &t->usxgmii;
	if (devad == MDIO_MMD_VEND1 && reg == VEND1_GLOBAL_CFG_1G)
		return &t->cfg_1g;
	return NULL;
}

static int aqr_test_read(struct mii_bus *bus, int addr, int devad, int reg)
{
	u16 *val = aqr_test_reg(bus, devad, reg);

	return val ? *val : -EIO;
}

static int aqr_test_write(struct mii_bus *bus, int addr, int devad, int reg, u16 val)
{
	u16 *old = aqr_test_reg(bus, devad, reg);

	if (!old)
		return -EIO;
	*old = val;
	return 0;
}

static void aqr_test_free_bus(void *bus)
{
	mdiobus_free(bus);
}

static struct aqr_test *aqr_test_new(struct kunit *test, phy_interface_t interface)
{
	struct aqr_test *t = kunit_kzalloc(test, sizeof(*t), GFP_KERNEL);
	struct mii_bus *bus = mdiobus_alloc();

	KUNIT_ASSERT_NOT_NULL(test, bus);
	KUNIT_ASSERT_EQ(test, 0, kunit_add_action_or_reset(test, aqr_test_free_bus, bus));
	KUNIT_ASSERT_NOT_NULL(test, t);

	bus->priv = t;
	bus->read_c45 = aqr_test_read;
	bus->write_c45 = aqr_test_write;

	mutex_init(&t->phydev.lock);
	t->phydev.mdio.bus = bus;
	t->phydev.is_c45 = true;
	t->phydev.interface = interface;
	t->phydev.priv = &t->priv;
	for (int i = 0; i < ARRAY_SIZE(aqr_driver); i++)
		if (aqr_driver[i].phy_id == PHY_ID_AQR113C)
			t->phydev.drv = &aqr_driver[i];
	KUNIT_ASSERT_NOT_NULL(test, t->phydev.drv);

	return t;
}

/* phylink asks for this on a port without "managed", such as lan10g */
static void usxgmii_autoneg_stays_on(struct kunit *test)
{
	struct aqr_test *t = aqr_test_new(test, PHY_INTERFACE_MODE_USXGMII);

	t->usxgmii = 0xa00b;
	KUNIT_EXPECT_EQ(test, 0, phy_config_inband(&t->phydev, LINK_INBAND_DISABLE));
	KUNIT_EXPECT_EQ(test, 0xa00b, t->usxgmii);
}

/* Both kinds of ports turn it on if it was off, and keep the other bits */
static void usxgmii_autoneg_turned_on(struct kunit *test)
{
	static const unsigned int modes[] = { LINK_INBAND_DISABLE, LINK_INBAND_ENABLE };
	struct aqr_test *t = aqr_test_new(test, PHY_INTERFACE_MODE_USXGMII);

	for (int i = 0; i < ARRAY_SIZE(modes); i++) {
		t->usxgmii = 0xa003;
		KUNIT_EXPECT_EQ(test, 0, phy_config_inband(&t->phydev, modes[i]));
		KUNIT_EXPECT_EQ(test, 0xa00b, t->usxgmii);
	}
}

/* SGMII works without it, so phylink still decides */
static void sgmii_autoneg_follows_phylink(struct kunit *test)
{
	struct aqr_test *t = aqr_test_new(test, PHY_INTERFACE_MODE_SGMII);

	for (int i = 0; i < AQR_NUM_GLOBAL_CFG; i++)
		if (aqr_global_cfg_regs[i].reg == VEND1_GLOBAL_CFG_1G)
			t->priv.global_cfg[i].interface = PHY_INTERFACE_MODE_SGMII;

	t->cfg_1g = VEND1_GLOBAL_CFG_SERDES_MODE_SGMII;
	KUNIT_EXPECT_EQ(test, 0, phy_config_inband(&t->phydev, LINK_INBAND_ENABLE));
	KUNIT_EXPECT_EQ(test, t->cfg_1g,
			VEND1_GLOBAL_CFG_SERDES_MODE_SGMII | VEND1_GLOBAL_CFG_AUTONEG_ENA);
	KUNIT_EXPECT_EQ(test, 0, phy_config_inband(&t->phydev, LINK_INBAND_DISABLE));
	KUNIT_EXPECT_EQ(test, t->cfg_1g, VEND1_GLOBAL_CFG_SERDES_MODE_SGMII);
}

/* The device tree of the CR1000A turns EEE off for lan10g at every speed */
static void eee_off_at_every_speed(struct kunit *test)
{
	static struct property props[] = {
		{ .name = "eee-broken-1000t", .next = &props[1] },
		{ .name = "eee-broken-2-5gt", .next = &props[2] },
		{ .name = "eee-broken-5gt", .next = &props[3] },
		{ .name = "eee-broken-10gt" },
	};
	struct aqr_test *t = aqr_test_new(test, PHY_INTERFACE_MODE_USXGMII);
	struct device_node *node = kunit_kzalloc(test, sizeof(*node), GFP_KERNEL);
	__ETHTOOL_DECLARE_LINK_MODE_MASK(expected) = {};

	KUNIT_ASSERT_NOT_NULL(test, node);
	node->properties = props;
	t->phydev.mdio.dev.of_node = node;
	linkmode_set_bit(ETHTOOL_LINK_MODE_1000baseT_Full_BIT, expected);
	linkmode_set_bit(ETHTOOL_LINK_MODE_2500baseT_Full_BIT, expected);
	linkmode_set_bit(ETHTOOL_LINK_MODE_5000baseT_Full_BIT, expected);
	linkmode_set_bit(ETHTOOL_LINK_MODE_10000baseT_Full_BIT, expected);

	of_set_phy_eee_broken(&t->phydev);
	KUNIT_EXPECT_TRUE(test, linkmode_equal(expected, t->phydev.eee_disabled_modes));
}

static struct kunit_case aquantia_cases[] = {
	KUNIT_CASE(eee_off_at_every_speed),
	KUNIT_CASE(usxgmii_autoneg_stays_on),
	KUNIT_CASE(usxgmii_autoneg_turned_on),
	KUNIT_CASE(sgmii_autoneg_follows_phylink),
	{}
};

static struct kunit_suite aquantia_suite = {
	.name = "aquantia",
	.test_cases = aquantia_cases,
};
kunit_test_suite(aquantia_suite);
