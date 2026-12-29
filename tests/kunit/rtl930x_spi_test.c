// SPDX-License-Identifier: GPL-2.0-only
/* Tests of the register access of rtl930x_spi.c. The driver talks to an SPI
 * controller that behaves like an RTL9303 with one PHY.
 * run.sh includes this file at the end of rtl930x_spi.c.
 */
#include <kunit/device.h>
#include <kunit/test.h>

#define TEST_REG	0x1234
#define FRAME_LEN	8
#define MAX_FRAMES	2000

struct spi_test {
	struct rtl930x_spi_priv priv;
	struct spi_controller *host;
	/* The switch */
	u32 regs[0x4000];
	u16 phy_data;
	bool phy_fails;
	int error;
	/* What the driver sent */
	u8 frames[MAX_FRAMES][FRAME_LEN];
	int num_frames;
};

static void chip_write(struct spi_test *t, u16 reg, u32 val)
{
	t->regs[reg / 4] = val;

	switch (reg) {
	case RTL930X_SMI_ACCESS_PHY_CTRL_1:
		if (!(val & RTL930X_SMI_PHY_CTRL1_CMD))
			break;
		t->regs[reg / 4] = val & ~RTL930X_SMI_PHY_CTRL1_CMD;
		if (t->phy_fails)
			t->regs[reg / 4] |= RTL930X_SMI_PHY_CTRL1_FAIL;
		else
			t->regs[RTL930X_SMI_ACCESS_PHY_CTRL_2 / 4] = t->phy_data;
		break;
	case RTL930X_L2_TBL_FLUSH_CTRL:
		t->regs[reg / 4] = val & ~RTL930X_L2_FLUSH_STS;
		break;
	case RTL930X_TBL_L2_METHOD_CTRL0:
		t->regs[reg / 4] = val & ~RTL930X_TBL_L2_METHOD_EXEC;
		break;
	}
}

static int chip_transfer(struct spi_controller *host, struct spi_message *msg)
{
	struct spi_test *t = *(struct spi_test **)spi_controller_get_devdata(host);
	struct spi_transfer *xfer = list_first_entry(&msg->transfers, struct spi_transfer,
						     transfer_list);
	const u8 *tx = xfer->tx_buf;
	u16 reg = get_unaligned_be16(tx + 1);

	msg->status = t->error;
	if (!list_is_singular(&msg->transfers) || xfer->len != FRAME_LEN)
		msg->status = -EINVAL;
	if (!msg->status) {
		if (t->num_frames < MAX_FRAMES)
			memcpy(t->frames[t->num_frames], tx, FRAME_LEN);
		t->num_frames++;
		if (tx[0] == 0x03) {
			memset(xfer->rx_buf, 0xff, 4);
			put_unaligned_be32(t->regs[reg / 4], xfer->rx_buf + 4);
		} else if (tx[0] == 0x02) {
			chip_write(t, reg, get_unaligned_be32(tx + 4));
		} else {
			msg->status = -EINVAL;
		}
		msg->actual_length = xfer->len;
	}
	spi_finalize_current_message(host);
	return 0;
}

static int spi_test_init(struct kunit *test)
{
	struct spi_test *t = kunit_kzalloc(test, sizeof(*t), GFP_KERNEL);
	struct device *dev;

	KUNIT_ASSERT_NOT_NULL(test, t);
	test->priv = t;
	dev = kunit_device_register(test, "rtl930x-spi-test");
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, dev);

	t->host = spi_alloc_host(dev, sizeof(t));
	KUNIT_ASSERT_NOT_NULL(test, t->host);
	*(struct spi_test **)spi_controller_get_devdata(t->host) = t;
	t->host->bus_num = -1;
	t->host->num_chipselect = 1;
	t->host->transfer_one_message = chip_transfer;
	KUNIT_ASSERT_EQ(test, 0, spi_register_controller(t->host));

	t->priv.spi = spi_alloc_device(t->host);
	KUNIT_ASSERT_NOT_NULL(test, t->priv.spi);
	strscpy(t->priv.spi->modalias, "rtl930x-spi-test");
	KUNIT_ASSERT_EQ(test, 0, spi_add_device(t->priv.spi));

	t->priv.regmap = devm_regmap_init(dev, &rtl930x_spi_regmap_bus, &t->priv,
					  &rtl930x_spi_regmap_cfg);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, t->priv.regmap);
	return 0;
}

static void spi_test_exit(struct kunit *test)
{
	struct spi_test *t = test->priv;

	if (t && t->host)
		spi_unregister_controller(t->host);
}

static void expect_sent(struct kunit *test, int i, const u8 *frame)
{
	struct spi_test *t = test->priv;

	KUNIT_ASSERT_GT(test, t->num_frames, i);
	KUNIT_EXPECT_MEMEQ(test, t->frames[i], frame, FRAME_LEN);
}

static void spi_test_read(struct kunit *test)
{
	static const u8 frame[] = { 0x03, 0x12, 0x34, 0, 0, 0, 0, 0 };
	struct spi_test *t = test->priv;
	u32 val = 0;

	t->regs[TEST_REG / 4] = 0x89abcdef;
	KUNIT_EXPECT_EQ(test, 0, regmap_read(t->priv.regmap, TEST_REG, &val));
	KUNIT_EXPECT_EQ(test, 0x89abcdef, val);
	KUNIT_EXPECT_EQ(test, 1, t->num_frames);
	expect_sent(test, 0, frame);
}

static void spi_test_write(struct kunit *test)
{
	static const u8 frame[] = { 0x02, 0x12, 0x34, 0, 0x89, 0xab, 0xcd, 0xef };
	struct spi_test *t = test->priv;

	KUNIT_EXPECT_EQ(test, 0, regmap_write(t->priv.regmap, TEST_REG, 0x89abcdef));
	KUNIT_EXPECT_EQ(test, 1, t->num_frames);
	expect_sent(test, 0, frame);
}

static void spi_test_error(struct kunit *test)
{
	struct spi_test *t = test->priv;
	u32 val;

	t->error = -EIO;
	KUNIT_EXPECT_EQ(test, -EIO, regmap_read(t->priv.regmap, TEST_REG, &val));
	KUNIT_EXPECT_EQ(test, -EIO, regmap_write(t->priv.regmap, TEST_REG, 0));
}

/* The page and register numbers have a different value in every nibble */
static void spi_test_phy_read(struct kunit *test)
{
	struct spi_test *t = test->priv;

	t->phy_data = 0xbeef;
	t->regs[RTL930X_SMI_GLB_CTRL / 4] = 0x0fbf5500;
	KUNIT_EXPECT_EQ(test, 0xbeef, rtl930x_smi_read_c22(&t->priv, 24, 0xa43, 0x1a));

	/* SMI buses 0 and 1 use Clause 22, and the others stay as they are */
	KUNIT_EXPECT_EQ(test, 0x0fbc5500, t->regs[RTL930X_SMI_GLB_CTRL / 4]);
	/* Register in bits 24 to 20, 0x1f, page in bits 14 to 3, a C22 read */
	KUNIT_EXPECT_EQ(test, 0x01afd218, t->regs[RTL930X_SMI_ACCESS_PHY_CTRL_1 / 4]);
	KUNIT_EXPECT_EQ(test, 0, t->regs[RTL930X_SMI_ACCESS_PHY_CTRL_3 / 4]);

	/* The port was written before the command replaced it with the data */
	for (int i = 0; i < t->num_frames; i++) {
		static const u8 port[] = { 0x02, 0xcb, 0x78, 0, 0, 24, 0, 0 };

		if (!memcmp(t->frames[i], port, FRAME_LEN))
			return;
	}
	KUNIT_FAIL(test, "port number not sent");
}

static void spi_test_phy_fail(struct kunit *test)
{
	struct spi_test *t = test->priv;

	t->phy_fails = true;
	KUNIT_EXPECT_EQ(test, 0xffff, rtl930x_smi_read_c22(&t->priv, 20, 0, MII_PHYSID1));
}

/* Bit 29 would move the entries to another port instead of dropping them */
static void spi_test_l2_flush(struct kunit *test)
{
	static const u8 flush[] = { 0x02, 0x94, 0x04, 0, 0x40, 0, 0, 0 };
	struct spi_test *t = test->priv;

	KUNIT_EXPECT_EQ(test, 0, rtl930x_spi_l2_clear(t->priv.regmap));
	expect_sent(test, 1, flush);
}

static struct kunit_case spi_test_cases[] = {
	KUNIT_CASE(spi_test_read),
	KUNIT_CASE(spi_test_write),
	KUNIT_CASE(spi_test_error),
	KUNIT_CASE(spi_test_phy_read),
	KUNIT_CASE(spi_test_phy_fail),
	KUNIT_CASE(spi_test_l2_flush),
	{}
};

static struct kunit_suite spi_test_suite = {
	.name = "rtl930x-spi",
	.init = spi_test_init,
	.exit = spi_test_exit,
	.test_cases = spi_test_cases,
};
kunit_test_suite(spi_test_suite);
