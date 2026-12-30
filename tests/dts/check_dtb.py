#!/usr/bin/env python3
"""Check a compiled device tree against the expected hardware values.

Usage: check_dtb.py FILE.dtb EXPECTED.toml

Always checked: fuse cells lie inside their fuse region, and reserved
memory regions do not overlap. EXPECTED.toml may contain:

  [[value]]        # a property has exactly this value
  node = "&label"  # or "/full/path"
  property = "gpios"
  value = ["&tlmm", 42, 1]  # or a string, or true if it only has to exist

  [[count]]        # a node has this many children
  node = "&qfprom"
  children = 19

  [[readable]]     # the cells of this fuse node lie in one of these ranges
  node = "&qfprom"
  start = 0x238
  end = 0x24c

  [[protected]]    # memory that Linux must not use
  name = "TZ"
  start = 0x4ac00000
  size = 0x400000
"""
import struct
import sys
from pathlib import Path


class Node:
    def __init__(self, path, parent):
        self.path, self.parent = path, parent
        self.props, self.children = {}, []

    def cells(self, name):
        data = self.props.get(name, b"")
        return list(struct.unpack(f">{len(data) // 4}I", data[:len(data) // 4 * 4]))

    def reg(self):
        """List of (start, size), using the cell sizes of the parent."""
        na, ns = (self.parent.cells(p)[0] if p in self.parent.props else default
                  for p, default in (("#address-cells", 2), ("#size-cells", 1)))
        cells, result = self.cells("reg"), []
        for i in range(0, len(cells), na + ns):
            start = size = 0
            for cell in cells[i:i + na]:
                start = start << 32 | cell
            for cell in cells[i + na:i + na + ns]:
                size = size << 32 | cell
            result.append((start, size))
        return result


def parse(blob):
    """Return {path: Node} of a flattened device tree."""
    magic, _, struct_at, strings_at = struct.unpack_from(">4I", blob)
    if magic != 0xD00DFEED:
        raise ValueError("not a device tree")
    nodes, node, at = {}, None, struct_at

    def string(pos):
        return blob[pos:blob.index(b"\0", pos)].decode()

    while True:
        token, = struct.unpack_from(">I", blob, at)
        at += 4
        if token == 1:  # begin node
            name = string(at)
            at += len(name) // 4 * 4 + 4
            parent = node
            path = f"{parent.path.rstrip('/')}/{name}" if parent else "/"
            node = nodes[path] = Node(path, parent)
            if parent:
                parent.children.append(node)
        elif token == 2:  # end node
            node = node.parent
        elif token == 3:  # property
            size, name = struct.unpack_from(">2I", blob, at)
            node.props[string(strings_at + name)] = blob[at + 8:at + 8 + size]
            at += 8 + (size + 3) // 4 * 4
        elif token == 9:  # end of tree
            return nodes


def check(nodes, expected):
    errors = []
    symbols = {name: data.rstrip(b"\0").decode()
               for name, data in nodes["/__symbols__"].props.items()}

    def find(name):
        path = symbols.get(name[1:]) if name.startswith("&") else name
        if path not in nodes:
            errors.append(f"{name}: no such node")
        return nodes.get(path)

    for node in nodes.values():
        if b"qcom,qfprom" in node.props.get("compatible", b"").split(b"\0"):
            limit = node.reg()[0][1]
            for cell in node.children:
                for start, size in cell.reg():
                    if start + size > limit:
                        errors.append(f"{cell.path}: ends at {start + size:#x}, "
                                      f"outside the {limit:#x} byte fuse region")

    readable = {}
    for item in expected.get("readable", []):
        readable.setdefault(item["node"], []).append((item["start"], item["end"]))
    for name, ranges in readable.items():
        node = find(name)
        for cell in node.children if node else []:
            for start, size in cell.reg():
                if not any(low <= start and start + size <= high for low, high in ranges):
                    errors.append(f"{cell.path}: not in a readable part of the fuses")

    reserved = sorted((start, start + size, node)
                      for node in getattr(nodes.get("/reserved-memory"), "children", [])
                      if node.props.get("status", b"okay\0") in (b"okay\0", b"ok\0")
                      for start, size in node.reg())
    for (_, end, a), (start, _, b) in zip(reserved, reserved[1:]):
        if start < end:
            errors.append(f"{a.path} overlaps {b.path}")

    for item in expected.get("value", []):
        node, name, value = find(item["node"]), item["property"], item["value"]
        if not node:
            continue
        if isinstance(value, bool):
            actual = name in node.props
        elif isinstance(value, str):
            actual = node.props.get(name, b"").rstrip(b"\0").decode(errors="replace")
        else:
            targets = [find(v) if isinstance(v, str) else v for v in value]
            value = [t.cells("phandle")[0] if isinstance(t, Node) else t for t in targets]
            actual = node.cells(name)
        if actual != value:
            errors.append(f"{node.path}: {name} is {actual}, expected {value}")

    for item in expected.get("count", []):
        node = find(item["node"])
        if node and len(node.children) != item["children"]:
            errors.append(f"{node.path}: {len(node.children)} children, "
                          f"expected {item['children']}")

    for item in expected.get("protected", []):
        at, end = item["start"], item["start"] + item["size"]
        for start, stop, node in reserved:
            if start <= at and "no-map" in node.props:
                at = max(at, stop)
        if at < end:
            errors.append(f"{item['name']}: {at:#x}-{end:#x} is not reserved with no-map")
    return errors


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    import tomllib  # Python 3.11, not needed by scripts that only use parse()
    nodes = parse(Path(sys.argv[1]).read_bytes())
    errors = check(nodes, tomllib.loads(Path(sys.argv[2]).read_text()))
    for error in errors:
        print(f"FAIL {error}")
    print(f"{sys.argv[1]}: {len(nodes)} nodes, {len(errors)} errors")
    sys.exit(bool(errors))


if __name__ == "__main__":
    main()
