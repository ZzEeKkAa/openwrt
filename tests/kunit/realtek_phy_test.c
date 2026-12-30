// SPDX-License-Identifier: GPL-2.0+
/* Test of the RTL8221B, the PHY of lan1 and lan2, in realtek_main.c. run.sh
 * appends this file to it, because the driver table is private.
 */
#include <kunit/test.h>

/* rtl822xb_config_init() uses the data that rtl822x_probe() allocates */
static void realtek_test_probe(struct kunit *test)
{
	bool found = false;

	for (int i = 0; i < ARRAY_SIZE(realtek_drvs); i++) {
		if (realtek_drvs[i].phy_id == 0x001cc848)
			found = true;
		if (realtek_drvs[i].config_init == rtl822xb_config_init)
			KUNIT_EXPECT_PTR_EQ_MSG(test, realtek_drvs[i].probe, &rtl822x_probe,
						"%s", realtek_drvs[i].name);
	}
	KUNIT_EXPECT_TRUE(test, found);
}

static struct kunit_case realtek_test_cases[] = {
	KUNIT_CASE(realtek_test_probe),
	{}
};

static struct kunit_suite realtek_test_suite = {
	.name = "realtek-phy",
	.test_cases = realtek_test_cases,
};
kunit_test_suite(realtek_test_suite);
