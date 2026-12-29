# CR1000A hardware

Facts that the port relies on, and where they come from. Tested on hardware
revision 0.0.D with stock firmware 3.6.0.2.

```
IPQ8072 SoC
├── Wi-Fi 2.4 / 5 GHz (on the SoC, ath11k AHB)
├── PCIe0 ── QCN9074, Wi-Fi 6 GHz (ath11k PCI)
├── PPE port 6 ── AQR113C ─────────────── "wan"     10G
├── PPE port 5 ── RTL9303 switch (managed over SPI)
│                 ├── port 8  ── AQR113C ── "lan10g"  10G
│                 ├── port 20 ── RTL8221B ─ "lan1"    2.5G
│                 ├── port 24 ── RTL8221B ─ "lan2"    2.5G
│                 └── port 25 ── MXL3711 ── "moca"    2.5G
├── eMMC, USB
└── Front LED: LP5562 (RGB) + FAN5646 (white)
```

## RTL9303 switch

The stock firmware and a_guy's device tree agree on these values:

| | Value |
|---|---|
| Ports | 8, 20, 24, 25, 27 |
| lan10g PHY (port 8) | Bus 2, address 0 |
| lan1 PHY (port 20) | Bus 0, address 7 |
| lan2 PHY (port 24) | Bus 1, address 3 |
| MoCA (port 25) | Address `0x0f`; a_guy reaches it from the SoC's bus |
| SerDes lanes | 3, 5, 6, 7, 9 |
| SPI | Bus `78b9000`, 12 MHz |

## GPIOs

| GPIO | Use | Status |
|---|---|---|
| 33 | 5 V switch for USB, according to a_guy. Verizon's DTS calls it `usb_mux_sel` | To test in PR 1.05 |
| 37 | Reset of the Ethernet PHYs | In use |
| 42, 44 | Buttons | In use |
| 56 | MoCA reset, found by a_guy | To test in PR 1.28 |
| 58 | PCIe reset in Verizon's DTS and stock 3.6.0.2. a_guy calls it the LED supply, but the LED stayed lit with it low | To test in PR 1.53 |
| 61 | PCIe reset in a_guy's DTS | See 58 |

The WAN PHY has address 8 on the SoC's MDIO bus. The LP5562 has address `0x30` on
I2C.

## Protected memory

From Verizon's
[`ipq8074-memory.dtsi`](https://github.com/ZzEeKkAa/linux/blob/cr1000a-verizon/arch/arm64/boot/dts/qcom/ipq8074-memory.dtsi).
New reservations must not overlap these. CI checks the list in
[`ipq8072-cr1000a.toml`](../../tests/dts/boards/ipq8072-cr1000a.toml), so change both
together:

| Region | Start | Size |
|---|---|---|
| TrustZone app data | `0x4A300000` | 1 MB |
| TrustZone apps | `0x4A400000` | 2 MB |
| U-Boot | `0x4A600000` | 4 MB |
| SBL | `0x4AA00000` | 1 MB |
| smem | `0x4AB00000` | 1 MB |
| TrustZone | `0x4AC00000` | 4 MB |
| Wi-Fi Q6 | `0x4B000000` | 95 MB |
| QDSS | `0x50F00000` | 1 MB |
| M3 dump | `0x51000000` | 1 MB |

The NSS cores use the 16 MB from `0x40000000`. PR 1.35 reserves them.

## Fuses

* **Reading the whole fuse area directly crashes the kernel**, already at the first
  word. Our kernel patch lets the driver read only `0x124` and `0x238` to `0x24b`,
  which the CPU needs, and returns 0 for the rest. Limiting the region to `0x250`
  bytes does not stop the crash. a_guy's releases 9 to 11 have no guard.
* **The mainline `sec-qfprom` driver does not work here.** TrustZone reports success
  but returns 0, also for words that are not 0. The wrong data looks valid.
* Keep the CPU calibration on the direct driver. Without it, CPU frequency control
  fails.

## Boot

* **U-Boot adds data to the device tree that kexec skips:** the memory, starting at
  `0x40000000`, and `soc_version_major` and `soc_version_minor`. With a start at
  `0x41000000` the router crashes later under Wi-Fi traffic. Without the SoC
  version, the Wi-Fi firmware crashes it. Our `kexec` copies both from the running
  system.
* **U-Boot v00.06 always starts the stock firmware.** Stock updates can install it,
  so do not run them on a router that should start OpenWrt.
* **One start of the stock firmware removes the OpenWrt boot commands.** What resets
  them is not known. See [how to restore them](../install/README.md#back-to-openwrt).
* **`0:APPSBLENV`, the U-Boot environment, has no second copy.** Back it up before
  every change.
