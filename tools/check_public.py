"""Check the repository tree for working paths, identifiers and audio assets."""
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# Assemble the denylist so this checker also passes its own scan.
FORBIDDEN = (
    "C:" + "\\" + "Users", "C:" + "/" + "Users", "mo" + "rit",
    "まる" + "いも", "marulimo-" + "shelf", "moon-farm-" + "game", "@" + "gmail",
)
AUDIO = {".mp3", ".wav", ".ogg"}


def main():
    needles = [tuple(term.encode(codec) for codec in ("utf-8", "utf-16-le", "utf-16-be"))
               for term in FORBIDDEN]
    count = assets = 0
    violations = []
    for directory, dirs, files in os.walk(ROOT):
        dirs[:] = sorted(d for d in dirs if d != ".git")
        for name in sorted(files):
            if name == ".git":
                continue
            file = Path(directory) / name
            relative = file.relative_to(ROOT)
            count += 1
            if file.is_symlink():
                violations.append(f"{relative.as_posix()}: symbolic link")
                continue
            data = file.read_bytes()
            label = relative.as_posix().encode("utf-8")
            for index, spellings in enumerate(needles, 1):
                if any(needle in data or needle in label for needle in spellings):
                    violations.append(f"{relative.as_posix()}: forbidden string #{index}")
            if relative.parts[0] == "assets":
                assets += 1
                if file.suffix.lower() in AUDIO:
                    violations.append(f"{relative.as_posix()}: audio source asset")
    if violations:
        for issue in violations:
            print(f"FAIL {issue}")
        return 1
    print(f"PASS public tree: {count} files scanned, {assets} assets, no forbidden strings or audio assets")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
