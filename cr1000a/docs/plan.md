# PR plan

What is left to do, in small pull requests. Finished work is only listed; its
details are in the pull requests. Update this file in the same PR when the plan
or a dependency changes.

Related: [hardware](hardware.md), [where the drivers come from](drivers.md).

## Goals

| Stage | Result |
|---|---|
| 1 | An image that boots from U-Boot and by kexec, with the WAN and all LAN ports working, NAT between them in hardware, and a router that shuts down before it overheats. No Wi-Fi, NSS or MoCA |
| 2 | Wi-Fi, then NSS offload with open firmware, in a new image with its own kernel |
| 3 | A second image with Qualcomm's closed NSS firmware, to compare both |
| 4 | Stable OpenWrt 25.12. **Unlikely:** it has kernel 6.12 and older Ethernet drivers, so it would be a partial second port |

## Pinned versions

| What | Version |
|---|---|
| OpenWrt base | [`365a1c4be6`](https://github.com/openwrt/openwrt/commit/365a1c4be6), `main` of 2026-12-29. Sync again only between groups of PRs, in a PR of its own |
| a_guy's release 11, the reference | [`126e0cbf5a`](https://github.com/tsg2k2/openwrt/commit/126e0cbf5a), branch `cr1000a-r11`, built on the older [`c535805d7d`](https://github.com/openwrt/openwrt/commit/c535805d7d) of 2026-12-27. Commit hashes below are from it. PRs merged before 2026-12-27 quote release 10 |
| MoCA driver | [kmod-phy-mxl371x](https://github.com/tsg2k2/kmod-phy-mxl371x) at `7d898266c777` |
| Wi-Fi board file | [firmware_qca-wireless](https://github.com/tsg2k2/firmware_qca-wireless) at `944f483bee54` |

Release 11 is a branch without a tag. Check it for fixes before each import.

## Done

| PR | Contents |
|---|---|
| 1.00–1.01d | [#1](https://github.com/ZzEeKkAa/openwrt/pull/1)–[#6](https://github.com/ZzEeKkAa/openwrt/pull/6): labels, tests, CI, Coverity, README |
| 1.02 | [#7](https://github.com/ZzEeKkAa/openwrt/pull/7): minimal board that boots from RAM, fuse guard |
| 1.02a, 1.02b | [#8](https://github.com/ZzEeKkAa/openwrt/pull/8), [#9](https://github.com/ZzEeKkAa/openwrt/pull/9): image build in CI, compiler cache |
| 1.06 | [#15](https://github.com/ZzEeKkAa/openwrt/pull/15): front LED in the device tree |
| 1.07, 1.09 | [#10](https://github.com/ZzEeKkAa/openwrt/pull/10): WAN port and full-size frames |
| 1.08 | [#26](https://github.com/ZzEeKkAa/openwrt/pull/26): AQR113C keeps the USXGMII negotiation on, for lan10g (0927). 0924 is not needed, OpenWrt's driver already does the same. 0926 moved to 1.22i |
| 1.10, 1.11 | [#22](https://github.com/ZzEeKkAa/openwrt/pull/22), [#23](https://github.com/ZzEeKkAa/openwrt/pull/23): `rtl_otto` fixes for a switch behind another SoC, both tag drivers (off) |
| 1.14 | [#25](https://github.com/ZzEeKkAa/openwrt/pull/25): switch module `kmod-rtl930x-spi` with patches 01, 02, 03, 04, 07, 10 and 13 of release 11 and our patch 90. In the image since 1.21. **Temporary**, until 1.22 |
| 1.21 | [#27](https://github.com/ZzEeKkAa/openwrt/pull/27): LAN ports on, WAN jack back to WAN, crash fix for the RTL8221B, EEE blocked on lan10g |
| 1.29, 1.30, 1.30a | [#12](https://github.com/ZzEeKkAa/openwrt/pull/12), [#13](https://github.com/ZzEeKkAa/openwrt/pull/13), [#17](https://github.com/ZzEeKkAa/openwrt/pull/17): kexec, start from RAM, kept settings |
| 1.55 | [#18](https://github.com/ZzEeKkAa/openwrt/pull/18): install to the eMMC. Not tested yet: the fallback to stock with an erased kernel |

**Dropped:** 1.03, the secure fuse driver ([#16](https://github.com/ZzEeKkAa/openwrt/pull/16)): TrustZone reports
success but returns zeros. 1.04, a separate package feed ([#14](https://github.com/ZzEeKkAa/openwrt/pull/14)): our
packages go to `package/`.

Unused numbers were merged into others: 1.12, 1.13, 1.15–1.20 and 1.23–1.26a into
the switch PRs, 1.33 and 1.34 into 1.32.

## How to read the tables

* **Needs** lists only direct dependencies. PRs after `T3:` must be on the router
  for the hardware test, but the code can be written earlier.
* **Lines** are estimates. **Over** marks whole imported files, which may exceed
  the limit of 500 lines.
* **T1** is a check without a build, **T2** a build or KUnit test, **T3** a test on
  the router.
* **Reassembly check:** the finished imported file is identical to release 11,
  except for differences that the PR lists. Our base is newer, so changes needed to
  fit it are such differences.

## What can run in parallel

| Track | Order |
|---|---|
| Board | 1.05, 1.50, 1.53 and 1.56 in any order |
| Temperature | 1.51 → 1.60 → 1.61 |
| LAN offload | 1.57 → 1.58 → 1.59; 1.52 |
| Switch | 1.22a to 1.22i, mostly in any order |
| Wi-Fi fixes (stage 2) | 2.02, 2.04, 2.05, 2.20 in any order; 2.03 → 2.06 |
| NSS core (stage 2) | 1.31, then 1.32 and 1.35 |
| NSS Ethernet hooks (stage 2) | 1.36 → 1.37 → 1.38; 1.39; 1.40 |
| NSS PPE offload (stage 2) | 1.41 → … → 1.49, strictly in order (one file) |
| NSS definitions and tools (stage 2) | 2.07 → 2.08; 2.15 |

**Next: 1.51 and 1.60**, then 1.57. Independent PRs may still conflict in the board
DTS and the kernel config. PRs that moved to another stage keep their number, so
some 1.xx are now in stage 2 or later.

## Stage 1: WAN and LAN, cool and offloaded

### Base

| PR | Contents | Needs | Source | Lines | Tests |
|---|---|---|---|---|---|
| 1.05 | USB, with GPIO 33 as the 5 V supply switch. Verizon's DTS calls that pin `usb_mux_sel`, so its purpose is unconfirmed | 1.02 | `fb8cdf903f`, `f79f844157` | 100 | T1: DTS check. T3: USB stick detected; check what GPIO 33 does by switching it off |

### LAN switch

LAN works since 1.21. **Still to test there:** a start after a power cut with traffic on a LAN port, internet through the WAN jack, lan10g at 10G, and the SerDes registers against a dump from stock. One start of stock removes the OpenWrt boot commands, so take that dump when stock runs anyway.

**1.22, after LAN works: move the switch support into `rtl_otto`.** Each PR writes one topic directly into the drivers of the `realtek` target and deletes the matching patches of 1.14. Release 11 shows the behaviour, not how to write it. The numbers are its patches; a **bold** one is in 1.14 and gets deleted, the others are never imported.

| PR | Topic | Patches |
|---|---|---|
| 1.22a | SPI driver: board values from the DTS, an unexpected chip is an error, no raw SPI debug access | none |
| 1.22b | Probe without the Realtek SoC, no L3 engine, counters over SPI | **02** |
| 1.22c | CPU port over Ethernet, VLANs and PVIDs under both taggers | **03**, **04**, **13**, 20, 22, **90** |
| 1.22d | SerDes and link: lane settings from the DTS, no hardware polling, lane repair | **01**, **07**, 08, **10** |
| 1.22e | Buffers for ports slower than the CPU link, timestamping | 06, 11 |
| 1.22f | Address table, multicast and traffic rules | 09, 14, 18, 19 |
| 1.22g | STP and link-local frames | 15, 16, 17, 21 |
| 1.22h | Storm control | 12 |
| 1.22i | EEE, off by default on lan10g, with the AQR113C fix 0926 of `bda9f70440` | 05, 23 |

Rules for each of them:

- Split it if it gets over 500 lines.
- Switches with their own Realtek SoC keep their behaviour. T2: comment `/build realtek`, and KUnit tests.
- T3: the LAN tests of 1.21 give the same result as before the PR, plus the part of the T3 below that belongs to the topic.
- Sources in release 11: `3394f0ba6e`, `07818ef801`, `2f9cb5bef0`, `4e1a93b76d`, `7eed4445d2`, `14fe5a1233`, `73ae8f6fda`, `18ab502408`.

At the end, the package only has the SPI driver and builds OpenWrt's files without patches, or with a few that only make them fit the `qualcommax` kernel. Then offer the changes to OpenWrt.

**T3 for 1.22:** repeat the LAN test with no drops under load, and UDP from a 10G host to a 2.5G port. Address table is correct after replugging. LLDP arrives on the right port. LACP, multicast, tagged VLANs and the storm limit work. A deliberate loop is blocked, also for broadcasts from the router. EEE stays off after a reboot.

- **Why 1.14 has only seven patches:** 01 to 04 are the SPI, tagging and VLAN base. Without 10 the SerDes code should not compile, because it uses types our kernel lacks. Without 07, ports show link after a power-on but pass no traffic. Without 13, a_guy saw the boot hang. The choice comes from reading the patches. With these seven, all three LAN ports pass traffic at 2.5G in 1.21.
- **Until 1.22e and 1.22g:** expect drops from 10G to slower ports, and do not create loops. LLDP and other link-local frames of the router do not leave a bridged port before 1.22g (from reading the code).
- **Until 1.22c:** VLAN filtering that is turned on for a bridge that already has its ports does not work until its VLANs change. DSA sets its flag only after the driver's function, and patch 22 fixes that. Turn it on before adding the ports (from reading the code).
- **Our patch 90** undoes a failed `tag_8021q` setup, which release 11 leaves half done.
- **Check in 1.22g:** on a bridge with VLAN filtering, the `rtl_otto-8021q` driver sends link-local frames without a tag for the port. Test LLDP and LACP there too.
- **1.22 stays in stage 1.**
- **Keep the results of 1.21:** the SerDes registers and test results are the reference for 1.22.
- **Faults of the patches to avoid in 1.22,** found in the review of [#25](https://github.com/ZzEeKkAa/openwrt/pull/25). None should matter until then with our DTS and `rtl_otto-8021q`, from reading the code:
  - 1.22a: the reset and chip select GPIOs are driven the wrong way round. A failed read of PHY data is returned as data. The check for the inline tag looks at the first DSA switch it finds, which is `qca_ppe`, and does not hold the lock until the register is written.
  - 1.22a: the register map stays known to the kernel after the driver is unbound. **Do not unload the module or bind it again before that**, reboot instead.
  - 1.22b: the probe keeps a reference to every `fixed-link` node.
  - 1.22c: a port without a PVID in a bridge with VLAN filtering takes tagged frames into the wrong VLAN. Patch 20 fixes that.
  - 1.22d: the lane repair can power up a lane that was just switched off, and is stopped only after its settings are freed.
- **Not limited to external switches yet:** many changes in the patches affect every switch, such as patch 03, which makes all ports of a VLAN untagged. That is fine in the copy, but not in `rtl_otto`.
- **Checked in 1.21:** a port in a bridge with VLAN filtering passes traffic, and still does after it leaves.
- **EEE on lan10g:** a_guy lost 24% of UDP packets from a 10G host to a 2.5G port with EEE on, and none with it off. Patch 05 turns EEE on by default, and "off" only survives a boot with patch 23, so 1.22i brings both together with the "off" default. OpenWrt's own netifd has the `eee` option.
- **EEE is blocked on lan10g until 1.22i:** without 0926, a_guy's port received nothing once EEE was negotiated. Unlike the WAN PHY, this AQR113C starts with EEE on (router, 2026-12-29). `eee-broken-*` in the DTS turns it off, with our patch 0928 for 2.5G and 5G. 1.22i removes both.
- **No `managed = "in-band-status"` for lan10g in 1.21:** with `realtek,no-hw-polling`, phylink would wait for a link that the switch only reports after phylink has forced it (from reading the code). With 0927 the port works without it (router, 2026-12-29).
- **Raw SPI debug access** is switched off at build time as in release 11, until 1.22a removes it.

**a_guy's release 11 is a reference, not a base.** The patches of 1.14 are only there to get LAN working, so do not improve them. Take later fixes of a_guy by behaviour, in the PR of their topic, and offer ours back.

### Temperature

The kernel already powers the router off when one of the 12 SoC sensors reaches 110 °C, from OpenWrt's DTS. Missing are the other hot chips, an earlier reaction, and a fallback if the shutdown hangs.

| PR | Contents | Needs | Source | Lines | Tests |
|---|---|---|---|---|---|
| 1.51 | Sensors: PMIC ADC and temperature alarm, drivers and DTS nodes. Measure every sensor idle and under load, those of the Ethernet PHYs too | 1.02 | `b04a36a348`, `fb8cdf903f` | 100 | T3: every sensor gives a plausible value, the values go into `hardware.md` |
| 1.60 | SoC: slow down the CPU at 95 °C, shut down at 105 °C. Forced power-off if the normal shutdown hangs | 1.51 | new | 80 | T1: DTS check, every zone has a critical trip below 110 °C. T3: a test DTS with low limits slows down and then shuts down, also with a blocked shutdown; the router stays off |
| 1.61 | The same for the PMIC, the four Ethernet PHYs and the RTL9303, with `kmod-rtl930x-thermal` | 1.21, 1.60 | `fb8cdf903f`, `3394f0ba6e`, new | 150 | T1: DTS check. T3: as in 1.60 for each chip; no false shutdown over 24 hours, a restart and replugged cables |

**Notes for 1.51, 1.60 and 1.61:**

- **The limits are a proposal** until 1.51 has measured the normal temperatures. For comparison: stock logs a warning at 99 °C and restarts at 110 °C (`arc_hwmon` of 3.6.0.2). a_guy slows the radios and NSS core down at 100 and 105 °C and restarts at 110 °C.
- **Shut down, not restart.** a_guy sets `hw_protection=reboot`, so a router that is still too hot starts again. With a shutdown somebody must unplug it. Not known yet: whether power-off works on this board, or whether the watchdog or PMIC starts it again.
- **The forced power-off is off today:** `CONFIG_THERMAL_EMERGENCY_POWEROFF_DELAY_MS` is 0, so a hanging shutdown leaves a hot router running. The option is for the whole target, so check that the delay suits other boards.
- **A wrong reading must not shut the router down.** The Aquantia driver returns the register without checking that it is valid, and an AQR113C can return invalid data after its reset. 1.61 has to reject such values first.
- The PHY drivers can register thermal zones themselves (`HWMON_C_REGISTER_TZ`), so the DTS probably only needs the zones and limits (from reading the code). Take each limit from the chip's own warning value.
- If a 10G PHY gets close to its limit in normal use, move `phy-thermal` from "Later" to here. It lowers the link speed of a hot port.

### LAN offload

**Possible without the NSS.** OpenWrt's `qca_ppe` already does NAT in hardware, but only for its own ports. It does not recognize lan1, lan2 and lan10g behind the RTL9303, so their traffic to the internet goes through the CPU. Release 11 adds that lookup in the same commit as the NSS hooks, but it does not need them (from reading the code).

Traffic between LAN ports of one bridge should already stay inside the RTL9303. Expected, not measured: 1.57 checks it.

| PR | Contents | Needs | Source | Lines | Tests |
|---|---|---|---|---|---|
| 1.57 | PPE offload: find LAN ports behind the RTL9303, with the switch's VLAN tag in both directions and the MAC address of the bridge | 1.21 | `73f88dcf0b`, only this part | 300 | T2: KUnit on port and tag lookup. T3: NAT for each LAN port, IPv4 and IPv6, both directions, with speed and CPU load before and after |
| 1.58 | PPE offload: bridges with VLAN filtering, and a LAN port outside the bridge | 1.57 | `73f88dcf0b`, only this part | 120 | T2: KUnit. T3: NAT from a tagged LAN, and with the WAN moved to lan1 |
| 1.52 | Software fast path respects a smaller MTU | 1.01 | `5676e46702` | 51 | T3: transfer through a link with a smaller MTU |
| 1.59 | **Offload on** by default, set only once, so that the user's choice survives an upgrade | 1.52, 1.58 | `fb8cdf903f`, `f27a89326b` | 40 | T1: script with mocks. T3: on after a first start; off stays off after an upgrade. Repeat all WAN and LAN tests |

**Notes for 1.57 to 1.59:**

- **Leave the NSS and Wi-Fi code out.** 1.43 and 1.45 add it in stage 2. Patch 0960 is only for Wi-Fi flows.
- **1.22c and 1.22e affect this.** 1.22c changes the VLAN tags that 1.57 looks up, so repeat the NAT test there. Without the CPU as a brake, more drops from 10G to 2.5G ports are likely until 1.22e, so 1.59 should wait for it if 1.57 shows them.
- Shaped traffic (SQM) needs its own check in 1.59: it must not bypass the shaper.

### Remaining kernel changes and final config

| PR | Contents | Needs | Source | Lines | Tests |
|---|---|---|---|---|---|
| 1.50 | Crash log kept across a reboot, watchdog panic | 1.02 | `4eed3b4994`, `0f63b06347`, `fb8cdf903f` | 120 | T1: log memory overlaps nothing. T3: a forced crash leaves a log |
| 1.53 | Wi-Fi and PCIe DTS nodes. Use GPIO 58 as the PCIe reset, as in Verizon's DTS and stock 3.6.0.2. a_guy uses GPIO 61 and calls 58 the LED supply, but the LED stayed lit with 58 low for 5 seconds (router, 2026-12-28). Still to test: that 58 resets the 6 GHz radio | 1.02 | `fb8cdf903f` | 45 | T1: DTS check. T3: PCIe device visible |
| 1.56 | eMMC supply: find out whether the DTS must describe one, and add it only then. See the notes below | 1.21 | new | 10 | T1: DTS check. T3: start after a power cut, eMMC stays in HS400, large write and read back without errors after `l11: disabling` |
| 1.54 | Final config of stage 1: package list, hardware crypto | 1.05, 1.22, 1.50, 1.53, 1.56, 1.59, 1.61 | `fb8cdf903f`, new | 100 | T1: `/dev/mem` off. T3: repeat all stage 1 tests on this image, 24 hours under load without errors and below the limits of 1.60 |

**Notes for 1.56:**

- Linux switches the regulator `l11` off about 32 seconds after the start, because nothing in our DTS uses it. OpenWrt's DTS for other boards, such as the 301w, names it as `vqmmc-supply` of the eMMC.
- It is probably not the eMMC supply here. Verizon's `ipq8074.dtsi` uses `ldo11` only for the SD card controller, which is off, and gives the eMMC no supply. `l11` read 2.944 V, while the eMMC signals at 1.8 V. With `l11` off, the eMMC stayed in HS400 and 20 MB read back correctly (router, 2026-12-29).
- **Do not copy `vqmmc-supply = <&l11>` without a reason.** If the tests pass with `l11` off, close 1.56 without a change. Still open: whether anything else on the board uses `l11`.

## Stage 2: Wi-Fi, then NSS offload

Stage 2 may change the kernel, so it always comes as a complete image. Packages from it do not install on a stage 1 image.

### Wi-Fi

| PR | Contents | Needs | Source | Lines | Tests |
|---|---|---|---|---|---|
| 2.01 | Board data, calibration, packages | 1.53; T3: 1.54 | `fb8cdf903f` | 80 | T1: calibration scripts with mocks. T3: three bands up, each with its own MAC address |
| 2.02 | Channel and 160 MHz fixes: 940, 960 | 1.01; T3: 2.01 | `24d8e02ec0` | 68 | T3: DFS channel starts, 160 MHz clients connect |
| 2.03 | Receive crash fixes: 962, 963, 964 | 1.01; T3: 2.01 | `24d8e02ec0` | 162 | T3: one hour of traffic without errors |
| 2.04 | Firmware restart fixes: 979, 981, 982 | 1.01; T3: 2.01 | `24d8e02ec0`, `b4ec62db68` | 78 | T3: forced firmware crash, clients reconnect |
| 2.05 | Quiet the hardware before a restart: 980, without its NSS part | 1.01; T3: 2.01 | `645494590e`, `ee45239cff` | 95 | T3: repeated firmware crashes, router stays up |
| 2.06 | Receive buffer guards and monitor ring fixes: 961, 965, 966. **Required by NSS offload** | 2.03; T3: 2.01 | `24d8e02ec0`, `1c01c2859f` | 453 | T3: repeat the traffic test |
| 2.20 | Slow down hot radios: 977, 978 and their thermal zones. **Without it, hot radios only stop at the shutdown of 1.60** | 1.60, 2.01 | `24d8e02ec0`, `fb8cdf903f` | 350 | T3: a test DTS with low limits lowers the transmit time and restores it; no shutdown under full Wi-Fi load |

**After 2.05 and 2.20 the router is usable without Wi-Fi offload.**

### NSS offload, open version

The kernel side and the offload are **one group, tested together**: the kernel side does nothing without the firmware and driver that use it. The PRs stay small and switched off until 2.18. Until then, T3 only shows that WAN, LAN and Wi-Fi still work. If the offload shows a bug in the kernel side, fix it there.

NSS files are imported whole and must match release 11. Their origin is described in [drivers.md](drivers.md).

#### Kernel side

| PR | Contents | Needs | Source | Lines | Tests |
|---|---|---|---|---|---|
| 1.31 | NSS core driver: binding, headers, documentation | 1.01 | `19a705c815`, `e5e52c8109` | 285 | T1: `dt_binding_check` |
| 1.32 | NSS core driver, whole file | 1.31 | `19a705c815` | 895, **over** | T1: reassembly check. T2: KUnit, bad firmware and out-of-range addresses are rejected |
| 1.35 | NSS DTS nodes with their thermal zones, and 48 MB memory reservation | 1.02, 1.31; T3: 1.32 | `e5e52c8109`, `fb8cdf903f` | 260 | T1: no overlap with Verizon's protected memory. T3: core reads `offline` |
| 1.36 | EDMA: receive buffer changes | 1.01 | `73f88dcf0b` | 230 | T3: repeat the WAN and LAN tests |
| 1.37 | EDMA: reserve and steer rings for the NSS | 1.36 | `73f88dcf0b` | 300 | T2: KUnit, reserve and release leave no ring behind |
| 1.38 | EDMA: start, stop and state of those rings | 1.37 | `73f88dcf0b` | 300 | T1: reassembly check |
| 1.39 | PPE: access rules | 1.01 | `73f88dcf0b`, `c2a85d77b6` | 195 | T2: KUnit on rule encoding |
| 1.40 | PPE: queues, scheduler, debug output | 1.01 | `73f88dcf0b` | 220 | T3: repeat the WAN and LAN tests |
| 1.41 | PPE offload: NSS flow set and shared headers | 1.37, 1.39 | `73f88dcf0b`, `6d3b74eb8a`, `e5e52c8109` | 285 | T2: KUnit on flow entries |
| 1.42 | PPE offload: downlink steering | 1.41 | `73f88dcf0b`, `c2a85d77b6` | 230 | T2: builds |
| 1.43 | PPE offload: Wi-Fi side of the port lookup. The LAN side is in 1.57 | 1.42, 1.57 | `73f88dcf0b`, 0960 | 250 | T2: KUnit on port lookup. T3: repeat the NAT test |
| 1.44 | PPE offload: remaining flow table hooks | 1.43 | `73f88dcf0b` | 350 | T3: repeat the NAT test |
| 1.45 | PPE offload: Wi-Fi in bridges with VLANs. The LAN side is in 1.58 | 1.44, 1.58 | `73f88dcf0b` | 100 | T2: builds |
| 1.46 | PPE offload: roaming clients | 1.45 | `73f88dcf0b` | 230 | T2: builds |
| 1.47 | PPE offload: LAN to Wi-Fi in one bridge | 1.46 | `73f88dcf0b`, `c2a85d77b6` | 480 | T2: KUnit on the table hash |
| 1.48 | PPE offload: Wi-Fi to LAN in one bridge. Close to the limit: move the last fix to its own PR if it grows | 1.47 | `73f88dcf0b`, `ac730cffcd`, `c147960c5c` | 495 | T2: KUnit on entry ageing |
| 1.49 | PPE offload: connection point for the Wi-Fi driver | 1.48 | `73f88dcf0b` | 395 | T1: reassembly check. T3: repeat all Ethernet and NAT tests, nothing changed |

**Number clash:** OpenWrt now uses the last VSI, 31, for `PPE_VSI_NO_VLAN` in `qca_ppe.h`. Release 11 uses the same one for `PPE_WIFI_L3_IF`, which therefore needs another number here.

#### Firmware, Wi-Fi side and driver

| PR | Contents | Needs | Source | Lines | Tests |
|---|---|---|---|---|---|
| 2.07 | Shared definitions, whole files | 1.01 | `e5e52c8109` | 1,558, **over** | T1: headers compile alone, memory areas do not overlap (`check-carves.sh`) |
| 2.08 | Interface between ath11k and the NSS driver | 2.07 | `e5e52c8109`, `19a705c815` | 465 | T1: `dt_binding_check` |
| 2.09 | ath11k `nss_offload.c`, whole file | 2.06, 2.08 | `6d3b74eb8a` (970), `ce540f84a7` | 2,115, **over** | T1: reassembly check. T2: ath11k builds |
| 2.10 | Calls from ath11k into it | 2.09; T3: 2.01 | `6d3b74eb8a` (970) | 263 | T3: Wi-Fi unchanged with offload not started |
| 2.11 | Patches 971, 972 | 2.10; T3: 2.01 | `6d3b74eb8a`, `ce540f84a7` | 216 | Same |
| 2.12 | Patch 973 | 2.11; T3: 2.01 | `6d3b74eb8a`, `5b3373bc68` | 499 | Same |
| 2.13 | Patches 974, 975, 976 | 2.12; T3: 2.01 | `6d3b74eb8a` | 250 | Same |
| 2.14 | Patches 983 and 423, plus the NSS part of 980 | 2.05, 2.13 | `7c05a28b95`, `24d8e02ec0` | 50 | T1: `check-ath11k-fixes.sh` |
| 2.15 | Ubicom32 toolchain | 1.01 | `7aa07b3541`, `b957f4d98a`, `1ac7ef21d7` | 200 | T2: compiles a small test program |
| 2.16 | NSS firmware | 2.14, 2.15 | `e5e52c8109`, `9a9a02ad11`, `4b524b1430` | 75 | T2: matches the certified hash (`check-blob.sh`) |
| 2.17 | `kmod-nss-wifi`, all source files | 1.32, 1.38, 1.40, 1.49, 2.16 | `e5e52c8109`, `9a9a02ad11` | 9,392, **over** | T1: reassembly check, `check-ppe-probe.sh`. T2: builds, existing KUnit suite |
| 2.18 | Start script and settings, **offload on** | 1.35, 2.01, 2.17; T3: 1.54 | `e5e52c8109`, `efc4fa95ac`, `2fabc27945` | 355 | T1: script with mocks. T3: offload follows the firewall setting; state reads `granted`, CPU load drops |
| 2.19 | Software fast path scripts | 2.01; T3: 2.18 | `e5e52c8109` | 252 | T1: scripts with mocks. T3: offload on and off without losing Wi-Fi |

## Stage 3: the Qualcomm firmware version

A second image, `nss-qcom`, from the same tree. It changes the same built-in Ethernet code as the open version, so it has its own kernel. It shares stage 1 and basic Wi-Fi with the open version. Source: [openwrt-ppe-nss](https://github.com/JuliusBairaktaris/openwrt-ppe-nss), branch `ppe-nss-6.18-20261205`.

| PR | Contents | Needs | Lines | Tests |
|---|---|---|---|---|
| 3.01 | Build setup for two images, `nss-open` and `nss-qcom` | 1.54 | 100 | T1: each image contains only its own NSS parts |
| 3.02 | Ethernet driver changes for Qualcomm's firmware | 3.01 | not counted yet | T3: repeat the WAN and LAN tests |
| 3.03 | NSS DTS nodes for this version | 3.01 | 200 | T1: same memory region as the open version, no overlap with protected memory |
| 3.04 | Qualcomm firmware package, version 12.5 | 1.01 | 75 | T1: download pinned by hash |
| 3.05 | `nss-wifi-drv`, whole driver | 3.02, 3.04 | 13,482, **over** | T2: builds. T1: matches its source branch |
| 3.06 | ath11k patches 900 to 918 | 2.04, 2.05, 3.05 | 3,189, **over** | T2: ath11k builds with offload |
| 3.07 | Settings and start script, **offload on** | 2.01, 3.03, 3.06 | 204 | T3: speed, CPU load and stability compared with the open version |

**Test LAN traffic early.** Nobody has run Qualcomm's firmware behind an RTL9303, and it may not understand the switch's tagged frames.

## Later

| Topic | Contents |
|---|---|
| Network | `fc65a989c8` stops duplicate multicast on Wi-Fi; IGMP snooping default |
| Temperature | `phy-thermal`, which lowers the link speed of a hot Ethernet port, and a page with temperatures in LuCI |
| MoCA web page | `luci-app-moca`, after 1.28 |
| Front LED | `27f3dcdb16` (`kmod-leds-fan5646`), `kmod-leds-lp5562`, `01_leds`. The DTS nodes exist since 1.06 |
| PHY extras, needs a new image | EEE control, cable test, jack LEDs (dark on lan1 and lan2 until then): the rest of `bda9f70440`, `dc4cd78e9d`, `fd07cb28d3`, `5b68f8dbdd`, `e5ecaf2c66`, `fa859b9bae` |

**Left out on purpose:** a_guy's `99-cr1000a-storage`, which reformats the stock
`data` partition and so resets the stock firmware, and the scripts that only
migrate settings from older a_guy releases.

### MoCA

| PR | Contents | Needs | Source | Lines | Tests |
|---|---|---|---|---|---|
| 1.27 | Kernel support: MAC from U-Boot environment. The driver no longer needs the PHY label patch 0941 | 1.01 | `ece86823e8` | 35 | T2: KUnit on MAC parsing, including bad input |
| 1.28 | Driver feed at `7d898266c7`, firmware, DTS with the PHY ID, **MoCA on** | 1.27 | `9138eb1486`, `fb8cdf903f`, `85b91bcf71` | 60 | T1: feed pinned to a fixed commit, settings match stock `/etc/clink/`. T3: link up, traffic both ways, also after a kexec; the chip leaves the coax about 10 seconds after the port goes down |

After 1.28 every Ethernet port works.
