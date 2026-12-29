// SPDX-License-Identifier: GPL-2.0+
/* Tests of tag_rtl_otto.c and tag_rtl_otto_8021q.c, with the LAN ports of the
 * CR1000A. run.sh copies this file to net/dsa of a kernel tree.
 */
#include <kunit/test.h>
#include <linux/dsa/8021q.h>
#include <linux/etherdevice.h>
#include <linux/if_vlan.h>

#include "tag.h"
#include "user.h"
#include "../bridge/br_private.h"

#define CPU_PORT	27
#define BRIDGE_NUM	3
#define PAYLOAD_LEN	100

static const int user_ports[] = { 8, 20, 24, 25 };

struct tag_test {
	struct dsa_switch_tree dst;
	struct dsa_switch ds;
	struct dsa_port cpu_dp;
	struct dsa_port dp[ARRAY_SIZE(user_ports)];
	struct dsa_bridge bridge;
	struct net_device *conduit;
	const struct dsa_device_ops *ops;
};

static const u8 host_mac[ETH_ALEN] = { 0x02, 0, 0, 0, 0, 0x01 };
static const u8 client_mac[ETH_ALEN] = { 0x02, 0, 0, 0, 0, 0x02 };
static const u8 lldp_mac[ETH_ALEN] = { 0x01, 0x80, 0xc2, 0, 0, 0x0e };

static void put_netdev(void *dev)
{
	free_netdev(dev);
}

static struct net_device *new_netdev(struct kunit *test, int priv_size, int queues)
{
	struct net_device *dev;

	dev = alloc_netdev_mqs(priv_size, "tagtest%d", NET_NAME_UNKNOWN,
			       ether_setup, queues, 1);
	KUNIT_ASSERT_NOT_NULL(test, dev);
	KUNIT_ASSERT_EQ(test, 0, kunit_add_action_or_reset(test, put_netdev, dev));
	return dev;
}

static void put_ops(void *ops)
{
	dsa_tag_driver_put(ops);
}

/* A switch with the user ports of the CR1000A, behind a conduit */
static struct tag_test *new_switch(struct kunit *test, int proto)
{
	struct tag_test *t = kunit_kzalloc(test, sizeof(*t), GFP_KERNEL);
	int i;

	KUNIT_ASSERT_NOT_NULL(test, t);
	t->ops = dsa_tag_driver_get_by_id(proto);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, t->ops);
	KUNIT_ASSERT_EQ(test, 0, kunit_add_action_or_reset(test, put_ops,
							   (void *)t->ops));

	INIT_LIST_HEAD(&t->dst.ports);
	t->ds.dst = &t->dst;

	/* Highest port first: the order of the list must not matter */
	for (i = ARRAY_SIZE(user_ports) - 1; i >= 0; i--) {
		struct dsa_port *dp = &t->dp[i];
		struct dsa_user_priv *p;

		dp->ds = &t->ds;
		dp->dst = &t->dst;
		dp->index = user_ports[i];
		dp->type = DSA_PORT_TYPE_USER;
		dp->cpu_dp = &t->cpu_dp;
		dp->stp_state = BR_STATE_FORWARDING;
		dp->user = new_netdev(test, sizeof(*p), 8);
		p = netdev_priv(dp->user);
		p->dp = dp;
		list_add_tail(&dp->list, &t->dst.ports);
	}

	t->conduit = new_netdev(test, 0, 1);
	t->conduit->dsa_ptr = &t->cpu_dp;
	t->cpu_dp.ds = &t->ds;
	t->cpu_dp.dst = &t->dst;
	t->cpu_dp.index = CPU_PORT;
	t->cpu_dp.type = DSA_PORT_TYPE_CPU;
	t->cpu_dp.conduit = t->conduit;
	t->cpu_dp.tag_ops = t->ops;
	t->cpu_dp.rcv = t->ops->rcv;
	list_add_tail(&t->cpu_dp.list, &t->dst.ports);
	return t;
}

static void join_bridge(struct kunit *test, struct tag_test *t, bool vlan_aware)
{
	struct net_bridge *br;
	int i;

	t->bridge.dev = new_netdev(test, sizeof(*br), 1);
	t->bridge.num = BRIDGE_NUM;
	br = netdev_priv(t->bridge.dev);
	if (vlan_aware)
		__set_bit(BROPT_VLAN_ENABLED, &br->options);
	for (i = 0; i < ARRAY_SIZE(user_ports); i++)
		t->dp[i].bridge = &t->bridge;
}

/* An untagged IPv4 frame, from its MAC header */
static struct sk_buff *new_frame(struct kunit *test, const u8 *dest)
{
	struct sk_buff *skb = alloc_skb(256, GFP_KERNEL);
	struct ethhdr *eth;
	int i;

	KUNIT_ASSERT_NOT_NULL(test, skb);
	skb_reserve(skb, 64);
	eth = skb_put(skb, ETH_HLEN);
	ether_addr_copy(eth->h_dest, dest);
	ether_addr_copy(eth->h_source, host_mac);
	eth->h_proto = htons(ETH_P_IP);
	for (i = 0; i < PAYLOAD_LEN; i++)
		skb_put_u8(skb, i);
	skb_reset_mac_header(skb);
	return skb;
}

/* The same frame must be left at the MAC header */
static void expect_frame(struct kunit *test, struct sk_buff *skb, const u8 *dest)
{
	struct sk_buff *want = new_frame(test, dest);

	KUNIT_EXPECT_EQ(test, skb->len, want->len);
	if (skb->len == want->len)
		KUNIT_EXPECT_MEMEQ(test, skb->data, want->data, want->len);
	kfree_skb(want);
}

/* What dsa_switch_rcv() does around the tag driver. Returns NULL and frees the
 * frame if the driver drops it.
 */
static struct sk_buff *receive(struct tag_test *t, struct sk_buff *skb)
{
	struct sk_buff *nskb;

	skb->protocol = eth_type_trans(skb, t->conduit);
	nskb = t->ops->rcv(skb, t->conduit);
	if (!nskb) {
		kfree_skb(skb);
		return NULL;
	}
	skb_push(nskb, ETH_HLEN);
	return nskb;
}

/* A frame as the switch sends it to the CPU with its own tag */
static struct sk_buff *new_cpu_tag_frame(struct kunit *test, int port, u8 reason)
{
	struct sk_buff *skb = new_frame(test, client_mac);
	u8 *tag;

	skb_push(skb, 20);
	memmove(skb->data, skb->data + 20, 2 * ETH_ALEN);
	tag = skb->data + 2 * ETH_ALEN;
	memset(tag, 0, 20);
	tag[0] = 0x88;
	tag[1] = 0x99;
	tag[2] = 0x04;
	tag[3] = reason;
	/* Bits outside of the port number must be ignored */
	tag[4] = 0xc0 | port;
	tag[5] = 0xff;
	skb_reset_mac_header(skb);
	return skb;
}

static struct sk_buff *new_vlan_frame(struct kunit *test, u16 tci)
{
	struct sk_buff *skb = new_frame(test, client_mac);

	skb = vlan_insert_tag(skb, htons(ETH_P_8021Q), tci);
	KUNIT_ASSERT_NOT_NULL(test, skb);
	return skb;
}

static u16 frame_tci(struct kunit *test, struct sk_buff *skb)
{
	struct vlan_ethhdr *hdr = (struct vlan_ethhdr *)skb->data;

	KUNIT_EXPECT_EQ(test, ntohs(hdr->h_vlan_proto), ETH_P_8021Q);
	return ntohs(hdr->h_vlan_TCI);
}

static void cpu_tag_xmit(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO);
	int i;

	for (i = 0; i < ARRAY_SIZE(user_ports); i++) {
		u8 want[20] = { 0x88, 0x99, 0x04, 0, 0x80, 0, 0x01, 0x04 };
		int port = user_ports[i];
		struct sk_buff *skb;

		/* Destination ports: 64 bits, the highest first */
		want[19 - port / 8] = 1 << (port % 8);
		skb = t->ops->xmit(new_frame(test, client_mac), t->dp[i].user);
		KUNIT_ASSERT_NOT_NULL(test, skb);
		KUNIT_EXPECT_MEMEQ(test, skb->data + 2 * ETH_ALEN, want, 20);

		/* Without the tag it is the original frame again */
		memmove(skb->data + 20, skb->data, 2 * ETH_ALEN);
		skb_pull(skb, 20);
		expect_frame(test, skb, client_mac);
		kfree_skb(skb);
	}
}

static void cpu_tag_rcv(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO);
	struct sk_buff *skb;
	int i;

	for (i = 0; i < ARRAY_SIZE(user_ports); i++) {
		skb = receive(t, new_cpu_tag_frame(test, user_ports[i], 0));
		KUNIT_ASSERT_NOT_NULL(test, skb);
		KUNIT_EXPECT_PTR_EQ(test, skb->dev, t->dp[i].user);
		KUNIT_EXPECT_FALSE(test, skb->offload_fwd_mark);
		expect_frame(test, skb, client_mac);
		kfree_skb(skb);
	}

	/* Ports that do not exist. 40 is 8 without its highest bit. */
	KUNIT_EXPECT_NULL(test, receive(t, new_cpu_tag_frame(test, 9, 0)));
	KUNIT_EXPECT_NULL(test, receive(t, new_cpu_tag_frame(test, 40, 0)));

	/* The tag is cut off */
	skb = new_cpu_tag_frame(test, user_ports[0], 0);
	skb_trim(skb, ETH_HLEN + 10);
	KUNIT_EXPECT_NULL(test, receive(t, skb));
}

/* The bridge must not forward again what the switch has forwarded, but has to
 * handle what the switch only passed to the CPU.
 */
static void cpu_tag_rcv_forward_mark(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO);
	struct sk_buff *skb;

	join_bridge(test, t, false);
	skb = receive(t, new_cpu_tag_frame(test, 24, 0));
	KUNIT_ASSERT_NOT_NULL(test, skb);
	KUNIT_EXPECT_TRUE(test, skb->offload_fwd_mark);
	kfree_skb(skb);

	skb = receive(t, new_cpu_tag_frame(test, 24, 1));
	KUNIT_ASSERT_NOT_NULL(test, skb);
	KUNIT_EXPECT_FALSE(test, skb->offload_fwd_mark);
	kfree_skb(skb);
}

/* The VLAN ID has 4 bits for the port. 8 and 24 are the same in them. */
static void vlan_id_per_port(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO_8021Q);
	int i;

	for (i = 0; i < ARRAY_SIZE(user_ports); i++) {
		u16 vid = dsa_tag_8021q_standalone_vid(&t->dp[i]);

		KUNIT_EXPECT_EQ(test, vid, 0xc00 + i);
		KUNIT_EXPECT_TRUE(test, vid_is_dsa_8021q(vid));
	}

	/* Ports numbered from 0 without gaps keep the IDs of the kernel */
	for (i = 0; i < ARRAY_SIZE(user_ports); i++)
		t->dp[i].index = i;
	for (i = 0; i < ARRAY_SIZE(user_ports); i++)
		KUNIT_EXPECT_EQ(test, dsa_tag_8021q_standalone_vid(&t->dp[i]),
				0xc00 + i);
}

/* Send on each port, and receive the same bytes: the frame must come back on
 * the same port. The conduit may also have moved the tag out of the frame.
 */
static void vlan_round_trip(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO_8021Q);
	int i, hwaccel;

	for (i = 0; i < ARRAY_SIZE(user_ports); i++) {
		for (hwaccel = 0; hwaccel < 2; hwaccel++) {
			struct sk_buff *skb = new_frame(test, client_mac);

			skb = t->ops->xmit(skb, t->dp[i].user);
			KUNIT_ASSERT_NOT_NULL(test, skb);
			KUNIT_EXPECT_EQ(test, frame_tci(test, skb), 0xc00 + i);

			if (hwaccel) {
				u16 tci = frame_tci(test, skb);

				kfree_skb(skb);
				skb = new_frame(test, client_mac);
				__vlan_hwaccel_put_tag(skb, htons(ETH_P_8021Q), tci);
			}

			skb = receive(t, skb);
			KUNIT_ASSERT_NOT_NULL(test, skb);
			KUNIT_EXPECT_PTR_EQ(test, skb->dev, t->dp[i].user);
			KUNIT_EXPECT_FALSE(test, skb_vlan_tag_present(skb));
			expect_frame(test, skb, client_mac);
			kfree_skb(skb);
		}
	}
}

static void vlan_priority(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO_8021Q);
	struct net_device *user = t->dp[0].user;
	struct sk_buff *skb = new_frame(test, client_mac);
	int tc;

	KUNIT_ASSERT_EQ(test, 0, netdev_set_num_tc(user, 8));
	for (tc = 0; tc < 8; tc++)
		KUNIT_ASSERT_EQ(test, 0, netdev_set_tc_queue(user, tc, 1, tc));

	skb_set_queue_mapping(skb, 5);
	skb = t->ops->xmit(skb, user);
	KUNIT_ASSERT_NOT_NULL(test, skb);
	KUNIT_EXPECT_EQ(test, frame_tci(test, skb), (5 << VLAN_PRIO_SHIFT) | 0xc00);

	skb = receive(t, skb);
	KUNIT_ASSERT_NOT_NULL(test, skb);
	KUNIT_EXPECT_EQ(test, skb->priority, 5);
	kfree_skb(skb);
}

static void vlan_bridge(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO_8021Q);
	u16 bridge_vid = dsa_tag_8021q_bridge_vid(BRIDGE_NUM);
	struct sk_buff *skb;

	join_bridge(test, t, false);

	/* The switch finds the port by the address */
	skb = t->ops->xmit(new_frame(test, client_mac), t->dp[2].user);
	KUNIT_ASSERT_NOT_NULL(test, skb);
	KUNIT_EXPECT_EQ(test, frame_tci(test, skb), bridge_vid);
	kfree_skb(skb);

	/* LLDP goes to this port alone */
	skb = t->ops->xmit(new_frame(test, lldp_mac), t->dp[2].user);
	KUNIT_ASSERT_NOT_NULL(test, skb);
	KUNIT_EXPECT_EQ(test, frame_tci(test, skb), 0xc02);
	kfree_skb(skb);

	/* The ID of the bridge only tells that some port of it received this */
	skb = receive(t, new_vlan_frame(test, bridge_vid));
	KUNIT_ASSERT_NOT_NULL(test, skb);
	KUNIT_EXPECT_PTR_EQ(test, dsa_port_bridge_dev_get(dsa_user_to_port(skb->dev)),
			    t->bridge.dev);
	KUNIT_EXPECT_TRUE(test, skb->offload_fwd_mark);
	expect_frame(test, skb, client_mac);
	kfree_skb(skb);
}

/* The bridge has its own VLANs, so the tag driver must not add one */
static void vlan_aware_bridge(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO_8021Q);
	struct sk_buff *skb;

	join_bridge(test, t, true);
	skb = t->ops->xmit(new_frame(test, client_mac), t->dp[0].user);
	KUNIT_ASSERT_NOT_NULL(test, skb);
	expect_frame(test, skb, client_mac);
	kfree_skb(skb);
}

static void vlan_rcv_drops(struct kunit *test)
{
	struct tag_test *t = new_switch(test, DSA_TAG_PROTO_RTL_OTTO_8021Q);
	struct sk_buff *skb = new_frame(test, client_mac);

	/* No tag, so the port is unknown, even if the data looks like a tag */
	skb->data[ETH_HLEN] = 0x0c;
	skb->data[ETH_HLEN + 1] = 0x00;
	KUNIT_EXPECT_NULL(test, receive(t, skb));
	/* The fifth port of a switch with four, and a second switch */
	KUNIT_EXPECT_NULL(test, receive(t, new_vlan_frame(test, 0xc04)));
	KUNIT_EXPECT_NULL(test, receive(t, new_vlan_frame(test, 0xc40)));
	/* A bridge that does not exist */
	KUNIT_EXPECT_NULL(test, receive(t, new_vlan_frame(test,
					dsa_tag_8021q_bridge_vid(BRIDGE_NUM))));
	/* A VLAN that no bridge port has */
	KUNIT_EXPECT_NULL(test, receive(t, new_vlan_frame(test, 100)));
}

static struct kunit_case tag_rtl_otto_cases[] = {
	KUNIT_CASE(cpu_tag_xmit),
	KUNIT_CASE(cpu_tag_rcv),
	KUNIT_CASE(cpu_tag_rcv_forward_mark),
	KUNIT_CASE(vlan_id_per_port),
	KUNIT_CASE(vlan_round_trip),
	KUNIT_CASE(vlan_priority),
	KUNIT_CASE(vlan_bridge),
	KUNIT_CASE(vlan_aware_bridge),
	KUNIT_CASE(vlan_rcv_drops),
	{}
};

static struct kunit_suite tag_rtl_otto_suite = {
	.name = "tag_rtl_otto",
	.test_cases = tag_rtl_otto_cases,
};
kunit_test_suite(tag_rtl_otto_suite);

MODULE_DESCRIPTION("KUnit tests of the rtl_otto tag drivers");
MODULE_LICENSE("GPL");
