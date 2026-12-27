#!/usr/bin/env python3
"""Choose the targets for a CI build.

Usage: dump-target-info.pl targets | select_targets.py CHOICE...

CHOICE is "target/subtarget", "target" for all of its subtargets, or
"all" for one subtarget of every target, which is what OpenWrt builds for
a pull request that changes generic files. Prints GitHub job outputs.
"""
import json
import sys


def select(available, choices):
    first = {}
    for name in available:
        first.setdefault(name.split("/")[0], name)
    if not choices:
        raise ValueError("no target given")
    selected = []
    for choice in choices:
        if choice == "all":
            found = list(first.values())
        else:
            found = [n for n in available if choice in (n, n.split("/")[0])]
        if not found:
            raise ValueError(f"unknown target: {choice}")
        selected += found
    selected = list(dict.fromkeys(selected))
    # Patches belong to the target, so check them once per target
    patches = {}
    for name in selected:
        patches.setdefault(name.split("/")[0], name)
    return selected, list(patches.values())


def matrix(names):
    return json.dumps([dict(zip(("target", "subtarget"), n.split("/"))) for n in names])


if __name__ == "__main__":
    try:
        targets, patches = select(sorted(line.split()[0] for line in sys.stdin if line.strip()),
                                  sys.argv[1:])
    except ValueError as error:
        sys.exit(f"::error::{error}")
    print(f"targets={matrix(targets)}")
    print(f"patches={matrix(patches)}")
