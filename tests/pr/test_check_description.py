import unittest
from pathlib import Path

from check_description import check

TEMPLATE = Path(__file__).resolve().parents[2] / ".github/pull_request_template"
GOOD = """Depends on: #1

## Comparison with Verizon and a_guy

| Compared with | Where I looked | Theirs | Ours | Verdict | Why, and evidence |
|---|---|---|---|---|---|
| Verizon | [DTS](https://example.org) | 8 KB | 592 bytes | **Mixed** | tested |
| a_guy release 10 | [DTS](https://example.org) | 8 KB | 592 bytes | Upgrade | tested |

| Another | table |
|---|---|
| a | b |
"""


class Description(unittest.TestCase):
    def bad(self, old, new, message):
        self.assertIn(old, GOOD)
        self.assertRegex("\n".join(check(GOOD.replace(old, new))), message)

    def test_good(self):
        self.assertEqual(check(GOOD), [])
        self.assertEqual(check(GOOD.replace("#1", "nothing").replace("\n", "\r\n")), [])

    def test_untouched_template(self):
        errors = "\n".join(check(TEMPLATE.read_text()))
        self.assertRegex(errors, "Depends on")
        self.assertRegex(errors, "no complete row for Verizon")

    def test_empty(self):
        self.assertEqual(len(check("")), 2)

    def test_depends_on(self):
        self.bad("Depends on: #1", "", "Depends on")
        self.bad("#1", "<!-- PRs -->", "Depends on")

    def test_comparison(self):
        self.bad("| Verdict |", "| Result |", "table is missing")
        self.bad("| Verizon |", "| Upstream |", "row for Verizon")
        self.bad("| Upgrade |", "| Better |", "unknown verdict")
        self.bad("| Upgrade | tested |", "| Downgrade | |", "empty cells")

    def test_local_path(self):
        self.bad("https://example.org", "../linux", "local paths")


if __name__ == "__main__":
    unittest.main()
