// SPDX-License-Identifier: GPL-2.0-only
/* Tests of the VLANs that otto_dsa.c sets up for the rtl_otto-8021q tagger, with
 * the LAN ports of the CR1000A. DSA's own code is the real one; the registers
 * and the VLAN table of the switch are in memory.
 * run.sh includes this file at the end of otto_dsa.c.
 */
#include <kunit/device.h>
#include <kunit/test.h>

#include "../../../../../net/bridge/br_private.h"
#include "../../../../../net/dsa/dsa.h"
#include "../../../../../net/dsa/switch.h"

#define TEST_CPU_PORT	27
#define TEST_PORT	24
#define TEST_BRIDGE	3

static const int test_ports[] = { 8, 20, TEST_PORT, 25 };

struct dsa_test {
	struct otto_dsa_priv *priv;
	struct otto_iso_cfg iso;
	struct otto_l2_cfg l2;
	struct otto_stp_cfg stp;
	struct otto_vlan_cfg vlan;
	struct dsa_switch_ops ops;
	struct dsa_switch_tree dst;
	struct dsa_switch ds;
	struct dsa_port dp[TEST_CPU_PORT + 1];
	struct dsa_bridge bridge;
	struct net_device *conduit;
	/* The switch */
	u32 regs[0x4000];
	struct otto_vlan_info vlans[MAX_VLANS];
	u16 pvid[TEST_CPU_PORT + 1];
	bool pvid_all_frames[TEST_CPU_PORT + 1];
	/* Adding the CPU port to this VLAN fails */
	u16 bad_vid;
	bool registered;
};

/* The VLAN table functions of the driver get no context */
static struct dsa_test *cur;

static int test_reg_read(void *ctx, unsigned int reg, unsigned int *val)
{
	*val = cur->regs[reg / 4];
	return 0;
}

static int test_reg_write(void *ctx, unsigned int reg, unsigned int val)
{
	cur->regs[reg / 4] = val;
	return 0;
}

static const struct regmap_config test_regmap_cfg = {
	.reg_bits = 32,
	.val_bits = 32,
	.reg_stride = 4,
	.max_register = 0xffff,
	.reg_read = test_reg_read,
	.reg_write = test_reg_write,
};

static void test_vlan_read(u32 vid, struct otto_vlan_info *info)
{
	*info = cur->vlans[vid];
}

static void test_vlan_set_tagged(u32 vid, struct otto_vlan_info *info)
{
	u64 untagged = cur->vlans[vid].untagged_ports;

	cur->vlans[vid] = *info;
	cur->vlans[vid].untagged_ports = untagged;
}

static void test_vlan_set_untagged(u32 vid, u64 ports)
{
	cur->vlans[vid].untagged_ports = ports;
}

static void test_pvid_set(struct otto_dsa_priv *priv, int port, u16 pvid, bool all_frames)
{
	cur->pvid[port] = pvid;
	cur->pvid_all_frames[port] = all_frames;
}

static void test_iso_set(struct otto_dsa_priv *priv, int port, u64 ports)
{
}

static int test_tag_vlan_add(struct dsa_switch *ds, int port, u16 vid, u16 flags)
{
	if (port == TEST_CPU_PORT && vid == cur->bad_vid)
		return -ENOMEM;
	return otto_dsa_tag_8021q_vlan_add(ds, port, vid, flags);
}

static void test_work(struct work_struct *work)
{
}

static void put_netdev(void *dev)
{
	free_netdev(dev);
}

static struct net_device *new_netdev(struct kunit *test, int priv_size)
{
	struct net_device *dev = alloc_netdev(priv_size, "ottotest%d", NET_NAME_UNKNOWN,
					      ether_setup);

	KUNIT_ASSERT_NOT_NULL(test, dev);
	KUNIT_ASSERT_EQ(test, 0, kunit_add_action_or_reset(test, put_netdev, dev));
	return dev;
}

static struct dsa_port *port_dp(struct dsa_test *t, int port)
{
	return dsa_to_port(&t->ds, port);
}

static u16 own_vid(struct dsa_test *t, int port)
{
	return dsa_tag_8021q_standalone_vid(port_dp(t, port));
}

/* The switch after its setup, with the inline CPU tag */
static int otto_test_init(struct kunit *test)
{
	struct dsa_test *t = kunit_kzalloc(test, sizeof(*t), GFP_KERNEL);
	struct otto_dsa_priv *priv;
	struct net_bridge *br;
	struct device *dev;

	KUNIT_ASSERT_NOT_NULL(test, t);
	priv = kunit_kzalloc(test, sizeof(*priv), GFP_KERNEL);
	KUNIT_ASSERT_NOT_NULL(test, priv);
	dev = kunit_device_register(test, "otto-dsa-test");
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, dev);
	cur = t;

	t->iso = otto_iso_930x_cfg;
	t->iso.set = test_iso_set;
	t->l2 = otto_l2_930x_cfg;
	t->l2.fast_age = NULL;
	t->stp = otto_stp_930x_cfg;
	t->stp.n_mst = 1;
	t->vlan = otto_vlan_930x_cfg;
	t->vlan.tables_read = test_vlan_read;
	t->vlan.set_tagged = test_vlan_set_tagged;
	t->vlan.set_untagged = test_vlan_set_untagged;
	t->vlan.port_pvid_set = test_pvid_set;
	t->ops = rtldsa_93xx_switch_ops;
	t->ops.tag_8021q_vlan_add = test_tag_vlan_add;

	t->priv = priv;
	priv->ds = &t->ds;
	priv->dev = dev;
	priv->family_id = RTL9300_FAMILY_ID;
	priv->r = &otto_dsa_930x_cfg;
	priv->iso = &t->iso;
	priv->l2 = &t->l2;
	priv->lag = &otto_lag_930x_cfg;
	priv->stp = &t->stp;
	priv->vlan = &t->vlan;
	priv->map = devm_regmap_init(dev, NULL, NULL, &test_regmap_cfg);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, priv->map);
	mutex_init(&priv->reg_mutex);
	spin_lock_init(&priv->uc_lm_lock);
	xa_init(&priv->l2_holds);
	INIT_DELAYED_WORK(&priv->vlan_mac_work, test_work);

	INIT_LIST_HEAD(&t->dst.ports);
	INIT_LIST_HEAD(&t->dst.list);
	t->ds.dev = dev;
	t->ds.priv = priv;
	t->ds.ops = &t->ops;
	t->ds.dst = &t->dst;
	t->ds.num_ports = TEST_CPU_PORT + 1;

	t->conduit = new_netdev(test, 0);
	/* DSA also has the ports that the board does not use */
	for (int i = 0; i <= TEST_CPU_PORT; i++) {
		t->dp[i].ds = &t->ds;
		t->dp[i].dst = &t->dst;
		t->dp[i].index = i;
		t->dp[i].cpu_dp = &t->dp[TEST_CPU_PORT];
		list_add_tail(&t->dp[i].list, &t->dst.ports);
	}
	t->dp[TEST_CPU_PORT].type = DSA_PORT_TYPE_CPU;
	t->dp[TEST_CPU_PORT].conduit = t->conduit;
	for (int i = 0; i < ARRAY_SIZE(test_ports); i++) {
		struct dsa_port *dp = &t->dp[test_ports[i]];

		dp->type = DSA_PORT_TYPE_USER;
		dp->user = new_netdev(test, 0);
		priv->ports[dp->index].phy = true;
		priv->ports[dp->index].dp = dp;
		priv->ports[dp->index].pm = BIT_ULL(TEST_CPU_PORT);
	}

	t->bridge.dev = new_netdev(test, sizeof(*br));
	t->bridge.num = TEST_BRIDGE;
	br = netdev_priv(t->bridge.dev);
	br->vlan_proto = htons(ETH_P_8021Q);

	KUNIT_ASSERT_EQ(test, 0, dsa_switch_register_notifier(&t->ds));
	rtnl_lock();
	list_add_tail(&t->dst.list, &dsa_tree_list);
	rtnl_unlock();
	t->registered = true;
	test->priv = t;
	return 0;
}

/* Also runs after a failed init */
static void otto_test_exit(struct kunit *test)
{
	struct dsa_test *t = test->priv;

	if (!t || !t->registered)
		return;

	rtnl_lock();
	if (t->ds.tag_8021q_ctx)
		dsa_tag_8021q_unregister(&t->ds);
	list_del(&t->dst.list);
	dsa_switch_unregister_notifier(&t->ds);
	rtnl_unlock();
	cancel_delayed_work_sync(&t->priv->vlan_mac_work);
}

/* A test must not end while it holds rtnl, or all later ones hang. So the
 * functions that run under it use KUNIT_EXPECT and return, never KUNIT_ASSERT.
 */
static void run_locked(struct kunit *test, void (*fn)(struct kunit *test, struct dsa_test *t))
{
	rtnl_lock();
	fn(test, test->priv);
	rtnl_unlock();
}

static int use_8021q(struct kunit *test, struct dsa_test *t)
{
	int err = otto_dsa_93xx_change_tag_protocol(&t->ds, DSA_TAG_PROTO_RTL_OTTO_8021Q);

	KUNIT_EXPECT_EQ(test, 0, err);
	return err;
}

/* What dsa_port_bridge_join() and dsa_port_bridge_leave() do around the driver */
static int join(struct dsa_test *t, int port)
{
	bool tx_fwd_offload;
	int err;

	port_dp(t, port)->bridge = &t->bridge;
	err = otto_dsa_port_bridge_join(&t->ds, port, t->bridge, &tx_fwd_offload, NULL);
	if (err)
		port_dp(t, port)->bridge = NULL;
	return err;
}

static void leave(struct dsa_test *t, int port)
{
	port_dp(t, port)->bridge = NULL;
	otto_dsa_port_bridge_leave(&t->ds, port, t->bridge);
}

/* DSA changes its own flag only after the driver's function */
static void filter_vlans(struct kunit *test, struct dsa_test *t, int port, bool on)
{
	KUNIT_EXPECT_EQ(test, 0, otto_vlan_port_filtering(&t->ds, port, on, NULL));
	port_dp(t, port)->vlan_filtering = on;
}

/* The port is alone with the CPU port and takes every frame into its own VLAN */
static void expect_standalone(struct kunit *test, struct dsa_test *t, int port)
{
	struct otto_dsa_port *p = &t->priv->ports[port];
	u16 vid = own_vid(t, port);

	KUNIT_EXPECT_FALSE(test, p->bridged);
	KUNIT_EXPECT_NULL(test, p->bridge_dev);
	KUNIT_EXPECT_EQ(test, BIT_ULL(TEST_CPU_PORT), p->pm);
	KUNIT_EXPECT_EQ(test, vid, p->pvid);
	KUNIT_EXPECT_EQ(test, vid, t->pvid[port]);
	KUNIT_EXPECT_TRUE(test, t->pvid_all_frames[port]);
	KUNIT_EXPECT_EQ(test, BIT_ULL(port) | BIT_ULL(TEST_CPU_PORT), t->vlans[vid].member_ports);
	KUNIT_EXPECT_EQ(test, BIT_ULL(port), t->vlans[vid].untagged_ports);
}

static void failed_join(struct kunit *test, struct dsa_test *t)
{
	u16 bridge_vid = dsa_tag_8021q_bridge_vid(TEST_BRIDGE);
	const int first = test_ports[0];

	if (use_8021q(test, t))
		return;
	for (int i = 0; i < ARRAY_SIZE(test_ports); i++)
		expect_standalone(test, t, test_ports[i]);

	t->bad_vid = bridge_vid;
	KUNIT_EXPECT_EQ(test, -ENOMEM, join(t, TEST_PORT));
	expect_standalone(test, t, TEST_PORT);
	KUNIT_EXPECT_EQ(test, 0, t->vlans[bridge_vid].member_ports);
	KUNIT_EXPECT_EQ(test, 0, t->priv->bridge_vid_ports[TEST_BRIDGE]);

	/* The next try works, and the bridge has no trace of the first */
	t->bad_vid = 0;
	KUNIT_EXPECT_EQ(test, 0, join(t, first));
	KUNIT_EXPECT_EQ(test, BIT_ULL(TEST_CPU_PORT), t->priv->ports[first].pm);
	KUNIT_EXPECT_EQ(test, 0, join(t, TEST_PORT));
	KUNIT_EXPECT_EQ(test, bridge_vid, t->pvid[TEST_PORT]);
	KUNIT_EXPECT_EQ(test, BIT_ULL(TEST_CPU_PORT) | BIT_ULL(first), t->priv->ports[TEST_PORT].pm);
	/* The CPU port was counted only once in the port's own VLAN */
	KUNIT_EXPECT_EQ(test, 0, t->vlans[own_vid(t, TEST_PORT)].member_ports);

	leave(t, TEST_PORT);
	leave(t, first);
	expect_standalone(test, t, TEST_PORT);
	expect_standalone(test, t, first);
	KUNIT_EXPECT_EQ(test, 0, t->vlans[bridge_vid].member_ports);
}

static void otto_test_failed_join(struct kunit *test)
{
	run_locked(test, failed_join);
}

static void otto_test_failed_join_cpu_port_first(struct kunit *test)
{
	struct dsa_test *t = test->priv;

	list_move(&t->dp[TEST_CPU_PORT].list, &t->dst.ports);
	run_locked(test, failed_join);
}

static void failed_tagger(struct kunit *test, struct dsa_test *t)
{
	t->priv->tag_proto = DSA_TAG_PROTO_RTL_OTTO;
	for (int i = 0; i < ARRAY_SIZE(test_ports); i++)
		t->priv->ports[test_ports[i]].pvid = i + 1;
	/* Ports are added by number: 8 and 20 are done, 25 is not reached */
	t->bad_vid = own_vid(t, TEST_PORT);

	KUNIT_EXPECT_EQ(test, -ENOMEM,
			otto_dsa_93xx_change_tag_protocol(&t->ds, DSA_TAG_PROTO_RTL_OTTO_8021Q));
	KUNIT_EXPECT_EQ(test, DSA_TAG_PROTO_RTL_OTTO, t->priv->tag_proto);
	KUNIT_EXPECT_NULL(test, t->ds.tag_8021q_ctx);
	for (int i = 0; i < ARRAY_SIZE(test_ports); i++) {
		struct otto_dsa_port *p = &t->priv->ports[test_ports[i]];

		KUNIT_EXPECT_EQ(test, 0, t->vlans[own_vid(t, test_ports[i])].member_ports);
		KUNIT_EXPECT_EQ(test, 0, p->pvid_8021q);
		KUNIT_EXPECT_EQ(test, i + 1, p->pvid);
	}

	t->bad_vid = 0;
	if (use_8021q(test, t))
		return;
	for (int i = 0; i < ARRAY_SIZE(test_ports); i++)
		expect_standalone(test, t, test_ports[i]);
}

static void otto_test_failed_tagger(struct kunit *test)
{
	run_locked(test, failed_tagger);
}

/* In the order of DSA: the bridge takes its VLANs back before the port leaves,
 * and VLAN filtering ends after it
 */
static void leave_filtering_bridge(struct kunit *test, struct dsa_test *t)
{
	struct switchdev_obj_port_vlan vlan = {
		.vid = 1,
		.flags = BRIDGE_VLAN_INFO_PVID | BRIDGE_VLAN_INFO_UNTAGGED,
	};

	if (use_8021q(test, t))
		return;

	KUNIT_EXPECT_EQ(test, 0, join(t, TEST_PORT));
	filter_vlans(test, t, TEST_PORT, true);
	KUNIT_EXPECT_EQ(test, 0, otto_vlan_port_add(&t->ds, TEST_PORT, &vlan, NULL));
	KUNIT_EXPECT_EQ(test, 1, t->pvid[TEST_PORT]);
	KUNIT_EXPECT_FALSE(test, t->pvid_all_frames[TEST_PORT]);

	KUNIT_EXPECT_EQ(test, 0, otto_vlan_port_del(&t->ds, TEST_PORT, &vlan));
	leave(t, TEST_PORT);
	filter_vlans(test, t, TEST_PORT, false);
	expect_standalone(test, t, TEST_PORT);
}

static void otto_test_leave_filtering_bridge(struct kunit *test)
{
	run_locked(test, leave_filtering_bridge);
}

static struct kunit_case otto_test_cases[] = {
	KUNIT_CASE(otto_test_failed_join),
	KUNIT_CASE(otto_test_failed_join_cpu_port_first),
	KUNIT_CASE(otto_test_failed_tagger),
	KUNIT_CASE(otto_test_leave_filtering_bridge),
	{}
};

static struct kunit_suite otto_test_suite = {
	.name = "rtl930x-dsa",
	.init = otto_test_init,
	.exit = otto_test_exit,
	.test_cases = otto_test_cases,
};
kunit_test_suite(otto_test_suite);
