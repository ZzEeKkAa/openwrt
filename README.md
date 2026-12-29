# OpenWrt for the Verizon CR1000A

This is a fork of [OpenWrt](https://github.com/openwrt/openwrt) that adds support
for the Verizon CR1000A router.

**The goal is a community build for the CR1000A:** images built in the open by
GitHub Actions on public runners, so that everyone can see how they were made.

> [!WARNING]
> Work in progress. You can [start an image from RAM](cr1000a/kexec/README.md)
> without changing the router. [Installing it](cr1000a/install/README.md) was
> tested on one router.

## How we work

* **a_guy's work is the main reference.** Their
  [release 11](https://github.com/tsg2k2/openwrt/tree/cr1000a-r11) already runs on
  this router, and most of the support comes from there. Authors keep the credit
  for their work.
* **Clean, small steps.** We start from current OpenWrt and add one feature per
  pull request, with tests, instead of one large change. This makes it easier to
  review, and to send changes to OpenWrt later.
* **Checked against Verizon's sources.** Every change is compared with the
  [kernel](https://github.com/ZzEeKkAa/linux/tree/cr1000a-verizon) and
  [U-Boot](https://github.com/ZzEeKkAa/u-boot/tree/cr1000a-verizon) sources that
  Verizon published, and with a_guy's release. The pull request says what is
  better, worse or the same. Verizon's code is only a reference and is not copied.

## Roadmap

1. An image that boots, with all Ethernet ports and MoCA
2. Wi-Fi, then hardware offload (NSS) with open firmware
3. A second image with Qualcomm's own NSS firmware, for comparison

Details: [the plan](cr1000a/docs/plan.md), [the hardware](cr1000a/docs/hardware.md)
and [where the drivers come from](cr1000a/docs/drivers.md).

## Contributing

Everyone is welcome: code, reviews, documentation, and tests on a real router.

* Open pull requests against the `cr1000a` branch. The template asks for the
  comparison and the tests.
* Keep a pull request to one topic, ideally under 500 lines.
* Sign off your commits, and follow OpenWrt's
  [rules for submitting patches](https://openwrt.org/submitting-patches).
* Run `tests/run.sh` before you push. The same checks run on every pull request.

This is a community project. It is not affiliated with Verizon or endorsed by
the OpenWrt project.

---

The original OpenWrt README follows.

![OpenWrt logo](include/logo.png)

OpenWrt Project is a Linux operating system targeting embedded devices. Instead
of trying to create a single, static firmware, OpenWrt provides a fully
writable filesystem with package management. This frees you from the
application selection and configuration provided by the vendor and allows you
to customize the device through the use of packages to suit any application.
For developers, OpenWrt is the framework to build an application without having
to build a complete firmware around it; for users this means the ability for
full customization, to use the device in ways never envisioned.

Sunshine!

## Download

Built firmware images are available for many architectures and come with a
package selection to be used as WiFi home router. To quickly find a factory
image usable to migrate from a vendor stock firmware to OpenWrt, try the
*Firmware Selector*.

* [OpenWrt Firmware Selector](https://firmware-selector.openwrt.org/)

If your device is supported, please follow the **Info** link to see install
instructions or consult the support resources listed below.

##

An advanced user may require additional or specific package. (Toolchain, SDK, ...) For everything else than simple firmware download, try the wiki download page:

* [OpenWrt Wiki Download](https://openwrt.org/downloads)

## Development

To build your own firmware you need a GNU/Linux, BSD or macOS system (case
sensitive filesystem required). Cygwin is unsupported because of the lack of a
case sensitive file system.

### Requirements

You need the following tools to compile OpenWrt, the package names vary between
distributions. A complete list with distribution specific packages is found in
the [Build System Setup](https://openwrt.org/docs/guide-developer/build-system/install-buildsystem)
documentation.

```
binutils bzip2 diff find flex gawk gcc-6+ getopt grep install libc-dev libz-dev
make4.1+ perl python3.8+ rsync subversion unzip which
```

### Quickstart

1. Run `./scripts/feeds update -a` to obtain all the latest package definitions
   defined in feeds.conf / feeds.conf.default

2. Run `./scripts/feeds install -a` to install symlinks for all obtained
   packages into package/feeds/

3. Run `make menuconfig` to select your preferred configuration for the
   toolchain, target system & firmware packages.

4. Run `make` to build your firmware. This will download all sources, build the
   cross-compile toolchain and then cross-compile the GNU/Linux kernel & all chosen
   applications for your target system.

### Related Repositories

The main repository uses multiple sub-repositories to manage packages of
different categories. All packages are installed via the OpenWrt package
manager called `opkg`. If you're looking to develop the web interface or port
packages to OpenWrt, please find the fitting repository below.

* [LuCI Web Interface](https://github.com/openwrt/luci): Modern and modular
  interface to control the device via a web browser.

* [OpenWrt Packages](https://github.com/openwrt/packages): Community repository
  of ported packages.

* [OpenWrt Routing](https://github.com/openwrt/routing): Packages specifically
  focused on (mesh) routing.

* [OpenWrt Video](https://github.com/openwrt/video): Packages specifically
  focused on display servers and clients (Xorg and Wayland).

## Support Information

For a list of supported devices see the [OpenWrt Hardware Database](https://openwrt.org/supported_devices)

### Documentation

* [Quick Start Guide](https://openwrt.org/docs/guide-quick-start/start)
* [User Guide](https://openwrt.org/docs/guide-user/start)
* [Developer Documentation](https://openwrt.org/docs/guide-developer/start)
* [Technical Reference](https://openwrt.org/docs/techref/start)

### Support Community

* [Forum](https://forum.openwrt.org): For usage, projects, discussions and hardware advise.
* [Support Chat](https://webchat.oftc.net/#openwrt): Channel `#openwrt` on **oftc.net**.

### Developer Community

* [Bug Reports](https://bugs.openwrt.org): Report bugs in OpenWrt
* [Dev Mailing List](https://lists.openwrt.org/mailman/listinfo/openwrt-devel): Send patches
* [Dev Chat](https://webchat.oftc.net/#openwrt-devel): Channel `#openwrt-devel` on **oftc.net**.

## License

OpenWrt is licensed under GPL-2.0
