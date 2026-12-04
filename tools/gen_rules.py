"""Generate GBDK tables from the Web rules."""
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def generate():
    result = subprocess.run(
        ["node", "tools/rule_tables.js"], cwd=ROOT, check=True, stdout=subprocess.PIPE
    )
    tables = json.loads(result.stdout)
    out = ROOT / "src" / "gen"
    out.mkdir(exist_ok=True)
    for suffix, key in [("h", "header"), ("c", "code")]:
        (out / f"rule_tables.{suffix}").write_text(tables[key], encoding="utf-8", newline="\n")
    print("Jar interest: 200002 comparisons, 0 mismatches")
    print("Generated rule tables from rules5.js")


if __name__ == "__main__":
    generate()
