#!/usr/bin/env python3
"""Keep a requirements document and its tests in agreement.

usage: check_traceability.py REQUIREMENTS.md TEST_ROOT [DELIVERABLE PREFIX]

DELIVERABLE and PREFIX default to D2 and "SOP Front End: " (REQUIREMENTS2.md);
REQUIREMENTS3.md is checked with D3 and "SOP Semantics: ". Requirement ids are
DELIVERABLE-Rn, e.g. D2-R1.

Each requirement in REQUIREMENTS2.md ends with a Tests line naming its test
file and its one negative test, then a table of rows "| ✓ | case | ..." (a
positive test) and "| ✗ | case | ..." (one SECTION of the negative test); an
empty case continues the row above. Fails (exit 1) when:
  - a named test is missing, is not tagged [D2-Rn] with [pos] or [neg] to
    match its row, or is not in the file the Tests line names;
  - a requirement has no positive test, or not exactly one negative test;
  - a negative test's SECTION names differ from the requirement's ✗ cases, or
    it has fewer than two cases;
  - a test named "SOP Front End: ..." or tagged [D2-Rn] is malformed (no
    requirement tag, not exactly one of [pos]/[neg], unknown requirement, or a
    name that does not start with its requirement), or is not named by any
    requirement;
  - the traceability matrix disagrees with the requirement or the test file.
"""

import pathlib
import re
import sys

PREFIX = "SOP Front End: "
RID = "D2-R"
STRING = r'"(?:[^"\\]|\\.)*"'
TEST_CASE = re.compile(
    r"TEST_CASE\(\s*((?:" + STRING + r"\s*)+),\s*((?:" + STRING + r"\s*)+)\)")
SECTION = re.compile(r"SECTION\(\s*((?:" + STRING + r"\s*)+)\)")


def literal(concatenated):
    return "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', concatenated))


def requirements(text):
    """Return ({id: {"pos", "neg", "cases", "file"}}, {id: matrix row})."""
    body, _, rest = text.partition("# Traceability matrix")
    matrix = rest.partition("# Considered and rejected")[0]
    evidence = {}
    parts = re.split(r"\*\*(" + RID + r"\d+)\.\*\*", body)[1:]
    for rid, chunk in zip(parts[::2], parts[1::2]):
        chunk = re.split(r"\n#+ ", chunk)[0]
        line = re.search(r"^\*\*Tests\*\* — `([^`]+)` · ✗ `" + rid +
                         r" ([^`]+)`\s*$", chunk, re.M)
        pos, cases = [], []
        for kind, case in re.findall(r"^\|\s*(✓|✗)\s*\|([^|]*)\|", chunk, re.M):
            case = case.strip()
            if not case:
                continue
            target = pos if kind == "✓" else cases
            if case in target:
                target.append(None)  # a repeated case: reported below
            target.append(case)
        evidence[rid] = {
            "pos": pos,
            "neg": [line.group(2)] if line else [],
            "cases": cases,
            "file": line.group(1) if line else None,
        }
    rows = {}
    for rid, where, npos, nneg in re.findall(
            r"^\| (" + RID + r"\d+)\s*\|[^|]*\|\s*`([^`]+)`\s*\|\s*(\d+)\s*\|\s*(\d+)\s*\|",
            matrix, re.M):
        rows[rid] = {"file": where, "pos": int(npos), "neg": int(nneg)}
    return evidence, rows


def tests(root):
    """Return {short name: (ids, polarity, sections, file)} for SOP tests."""
    found, errors = {}, []
    for path in sorted(pathlib.Path(root).rglob("*.cpp")):
        text = path.read_text()
        matches = list(TEST_CASE.finditer(text))
        for i, match in enumerate(matches):
            name, tags = literal(match.group(1)), literal(match.group(2))
            if not (name.startswith(PREFIX) or "[" + RID in tags):
                continue
            where = path.relative_to(root).as_posix()
            end = matches[i + 1].start() if i + 1 < len(matches) else len(text)
            sections = [literal(s.group(1))
                        for s in SECTION.finditer(text, match.end(), end)]
            ids = re.findall(r"\[(" + RID + r"\d+)\]", tags)
            polarity = [p for p in ("pos", "neg") if "[" + p + "]" in tags]
            short = name[len(PREFIX):]
            if not name.startswith(PREFIX):
                errors.append(f"{where}: '{name}' is tagged but not named '{PREFIX}...'")
            if len(ids) != 1:
                errors.append(f"{where}: '{name}' needs exactly one [" + RID + "n] tag")
            if len(polarity) != 1:
                errors.append(f"{where}: '{name}' needs exactly one of [pos]/[neg]")
            if ids and not short.startswith(ids[0] + " "):
                errors.append(f"{where}: '{name}' does not start with {ids[0]}")
            if short in found:
                errors.append(f"{where}: duplicate test name '{name}'")
            found[short] = (ids, polarity, sections, where)
    return found, errors


def main(requirements_path, test_root):
    evidence, rows = requirements(pathlib.Path(requirements_path).read_text())
    found, errors = tests(test_root)
    if not evidence:
        errors.append("no " + RID + "n requirements found in " + requirements_path)

    named = set()
    for rid, req in evidence.items():
        if None in req["pos"] or None in req["cases"]:
            errors.append(f"{rid}: a case is listed twice (use an empty case "
                          "to continue a row)")
            req["pos"] = list(dict.fromkeys(c for c in req["pos"] if c))
            req["cases"] = list(dict.fromkeys(c for c in req["cases"] if c))
        if req["file"] is None:
            errors.append(f"{rid}: no '**Tests** — `file` · ✗ `{rid} ...`' line")
        if not req["pos"]:
            errors.append(f"{rid}: no ✓ row names a positive test")
        for kind in ("pos", "neg"):
            for short in req[kind]:
                full = f"{rid} {short}"
                named.add(full)
                if full not in found:
                    errors.append(f"{rid}: named test '{PREFIX}{full}' does not exist")
                    continue
                ids, polarity, sections, where = found[full]
                if ids != [rid] or polarity != [kind]:
                    errors.append(f"{rid}: '{PREFIX}{full}' is not tagged [{rid}][{kind}]")
                if req["file"] and where != req["file"]:
                    errors.append(f"{rid}: '{full}' is in {where}, the Tests "
                                  f"line says {req['file']}")
                if kind == "neg" and sections != req["cases"]:
                    errors.append(f"{rid}: SECTIONs of '{full}' differ from its "
                                  f"✗ cases\n    doc:   {req['cases']}\n"
                                  f"    tests: {sections}")
        if len(req["cases"]) < 2:
            errors.append(f"{rid}: fewer than two ✗ cases")
        negs = [s for s, (ids, pol, _, _) in found.items()
                if ids == [rid] and pol == ["neg"]]
        if len(negs) > 1:
            errors.append(f"{rid}: more than one [neg] test: {negs}")

        row = rows.get(rid)
        if row is None:
            errors.append(f"{rid}: missing from the traceability matrix")
            continue
        if (row["file"], row["pos"], row["neg"]) != (
                req["file"], len(req["pos"]), len(req["cases"])):
            errors.append(f"{rid}: matrix row ({row['file']}, {row['pos']} ✓, "
                          f"{row['neg']} ✗) differs from the requirement "
                          f"({req['file']}, {len(req['pos'])} ✓, "
                          f"{len(req['cases'])} ✗)")
    for rid in rows:
        if rid not in evidence:
            errors.append(f"{rid}: in the traceability matrix but not a requirement")

    for short, (ids, _, _, where) in sorted(found.items()):
        if ids and ids[0] not in evidence:
            errors.append(f"{where}: '{PREFIX}{short}' names unknown requirement {ids[0]}")
        elif short not in named:
            errors.append(f"{where}: '{PREFIX}{short}' is not named by any requirement")

    for error in errors:
        print("traceability:", error)
    if errors:
        return 1
    cases = sum(len(r["cases"]) for r in evidence.values())
    print(f"traceability: {len(evidence)} requirements, {len(found)} tests, "
          f"{cases} negative cases; requirements and tests agree")
    return 0


if __name__ == "__main__":
    if len(sys.argv) not in (3, 5):
        sys.exit(__doc__)
    if len(sys.argv) == 5:
        RID = sys.argv[3] + "-R"
        PREFIX = sys.argv[4]
    sys.exit(main(sys.argv[1], sys.argv[2]))
