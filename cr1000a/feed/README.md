# CR1000A package feed

Packages for the Verizon CR1000A that do not depend on one OpenWrt version, for
example drivers built as modules. Each package has its own folder here.

`feeds.conf.default` already lists this feed, so it is used in place:

```sh
./scripts/feeds update cr1000a
./scripts/feeds install -a -p cr1000a
```

Another OpenWrt branch can use the same packages. Add this line to its
`feeds.conf`, with the full hash of a commit from the `cr1000a` branch:

```
src-git --root=cr1000a/feed cr1000a https://github.com/ZzEeKkAa/openwrt.git^COMMIT
```

Packages that download sources must name an exact version: a `PKG_HASH` or
`PKG_MIRROR_HASH`, and for git a full commit hash. `tests/feed/test_feed.py`
checks this.
