# Where the drivers come from

What the stock firmware uses, what a_guy's port is based on, and what we can check
against. Based on source code, the unpacked stock firmware and GitHub history.

| Part | Stock | a_guy, our reference |
|---|---|---|
| RTL9303 switch | Closed Realtek program over raw SPI, **no kernel driver** | OpenWrt's `realtek` drivers and a new SPI layer |
| MoCA (MXL3711) | `mxl_moca_ctrl.ko` and closed tools | [hurrian/kmod-phy-mxl371x](https://github.com/hurrian/kmod-phy-mxl371x), heavily reworked |
| Wired Ethernet | Qualcomm `qca-nss-dp` and `qca-ssdk` | OpenWrt's `qca_edma` and `qca_ppe`, added in [#22381](https://github.com/openwrt/openwrt/pull/22381) |
| Wired offload | Qualcomm NSS | [#24806](https://github.com/openwrt/openwrt/pull/24806), already in our base, with changes for the switch |
| NSS Wi-Fi offload | Qualcomm firmware and `qca-nss-drv` | New firmware and driver |

Two closed firmware files are unavoidable: the Wi-Fi radios and the MoCA chip.
Verizon's code and programs are only used to check facts. Nothing is copied.

## RTL9303 switch

* Verizon's kernel source describes only a raw SPI device (`qti,spidev`). At boot,
  `/etc/init.d/rtl-9303` starts `/usr/bin/usrApp`, Realtek's SDK 3.6.2.56 as a
  normal program, which sets up the whole switch. **So the kernel source has nothing
  to compare with.**
* The kernel sees one port, `dp5`. Stock separates the LAN ports with VLANs inside
  the switch, and turns EEE on for all five ports.
* `usrApp` has a board profile, `RTL9303_8XGE`, and commands to read registers.
  Register values read on stock are known-good values for ours, most useful for the
  SerDes.
* a_guy's package copies OpenWrt's switch drivers at build time and changes them with
  23 patches. We keep these files and numbers unchanged. **Our own fixes are separate
  patches from number 90** and are offered to a_guy.
* SPI support in OpenWrt's own `rtl_otto` driver could replace most of the patches.
  Look at that once LAN works.

## MoCA

* The stock module loads the firmware over MDIO. Closed tools (`clnkrst`, `clnkcfg`)
  configure the chip from `/etc/clink/`.
* The startup sequence of the open driver began as a guess from disassembled code.
  a_guy then worked out the firmware loading, the reset and the configuration.
* The stock module says `license=GPL`, but its source is in none of Verizon's
  releases. It is worth asking Verizon for it.

## NSS Wi-Fi offload

| | Open, stage 2 | Qualcomm firmware, stage 3 | Full Qualcomm stack |
|---|---|---|---|
| Source | a_guy release 11 | [openwrt-ppe-nss](https://github.com/JuliusBairaktaris/openwrt-ppe-nss), branch `ppe-nss-6.18-20261205` | [qosmio/openwrt-ipq](https://github.com/qosmio/openwrt-ipq) |
| NSS firmware | Open, [nss-wifi-firmware](https://github.com/tsg2k2/nss-wifi-firmware) | **Closed** | **Closed** |
| Wired Ethernet | `qca_edma`, `qca_ppe` | Same | `qca-nss-dp`, `qca-ssdk` |
| Kernel | 6.18 | 6.18 on that branch | 6.12 |
| Tested on | CR1000A | Xiaomi AX3600 | Not on a CR1000A |

* The first two share the Ethernet drivers, so all LAN, WAN and MoCA work serves
  both. The third would need a second set and fits only OpenWrt 25.12.
* **Two images, chosen at boot,** instead of a switch at runtime: both change the same
  Ethernet and ath11k functions, and both claim the same NSS core and memory.
* **Main unknown of stage 3:** nobody has run Qualcomm's firmware behind an RTL9303. It
  may not handle the extra tag on LAN frames. Test this early, and check the license
  of the firmware before publishing images.
* a_guy's core addresses, interrupts, memory region and clock speeds match Verizon's
  `ipq8074.dtsi`.

## Qualcomm sources, reference only

On CodeLinaro, below `https://git.codelinaro.org/clo/qsdk/oss/`:

| Component | Repository | Branch |
|---|---|---|
| Baseline of Verizon's kernel | `kernel/linux-ipq-5.4` | `NHSS.QSDK.12.1.5` |
| Baseline of Verizon's U-Boot | `boot/u-boot-2016` | `NHSS.QSDK.12.1.5` |
| Ethernet driver | `lklm/nss-dp` | `NHSS.QSDK.12.2` |
| Switch SDK | `lklm/qca-ssdk` | `NHSS.QSDK.12.1.5.r3` |
| NSS drivers | `lklm/nss-drv`, `lklm/nss-clients`, `lklm/qca-nss-ecm` | not checked |
| ath11k board data | `ath11k-bdf` | `NHSS.QSDK.12.4.5` |
