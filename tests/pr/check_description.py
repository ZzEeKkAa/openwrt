#!/usr/bin/env python3
"""Check a pull request description, given in the PR_BODY variable.

It must start with a "Depends on:" line, and compare the change with
Verizon and a_guy using the table from .github/pull_request_template.
"""
import os
import re
import sys

VERDICTS = {"same", "upgrade", "downgrade", "mixed", "no counterpart"}
COLUMNS = ["compared with", "where i looked", "theirs", "ours", "verdict",
           "why, and evidence"]


def check(body):
    errors = []
    body = re.sub(r"<!--.*?-->", "", body, flags=re.S)
    lines = [line.strip() for line in body.splitlines() if line.strip()]

    first = lines[0] if lines else ""
    if not re.match(r"Depends on:\s*(nothing\b|.*#\d+)", first, re.I):
        errors.append('the first line must be "Depends on: nothing" or '
                      '"Depends on: #1, #2"')

    if re.search(r"/Users/|/home/|\.\./", body):
        errors.append("remove local paths, link to a repository instead")

    rows = [[cell.strip(" *") for cell in re.split(r"(?<!\\)\|", line)[1:-1]]
            for line in lines if line.startswith("|")]
    start = next((i for i, row in enumerate(rows)
                  if [cell.lower() for cell in row] == COLUMNS), None)
    if start is None:
        return errors + ["the comparison table is missing"]

    compared = set()
    for row in rows[start + 2:]:
        if len(row) != len(COLUMNS):
            break  # another table
        if not all(row):
            errors.append(f"comparison row \"{row[0]}\" has empty cells")
            continue
        if row[4].lower() not in VERDICTS:
            errors.append(f"unknown verdict \"{row[4]}\"")
        compared.add(row[0].lower())
    for name in ("Verizon", "a_guy"):
        if not any(row.startswith(name.lower()) for row in compared):
            errors.append(f"the comparison has no complete row for {name}")
    return errors


if __name__ == "__main__":
    problems = check(os.environ.get("PR_BODY", ""))
    for problem in problems:
        print(f"::error::Pull request description: {problem}")
    sys.exit(bool(problems))
