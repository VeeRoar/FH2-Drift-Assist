"""Package a built installer with the sources used to make it."""
import hashlib
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
DIST = ROOT / "dist"
ASSET = DIST / "FH2-Drift-Assist-0.10.0-win-x64.zip"


def build():
    docs = ["README.md", "README.zh-Hant.md", "THIRD-PARTY-NOTICES.md", "LICENSE"]
    licenses = sorted(p.relative_to(ROOT) for p in (ROOT / "licenses").glob("*.txt"))
    source = [Path(n) for n in [*docs, "build.ps1", "package.py", "RELEASE.md", ".gitignore"]]
    source.extend(licenses)
    for folder, extensions in (("src", {".c", ".h", ".def", ".sql"}), ("installer", {".cs", ".xml"}),
                               ("tests", {".c", ".h", ".py"}), ("preset", {".ini"})):
        source.extend(sorted(p.relative_to(ROOT) for p in (ROOT / folder).rglob("*") if p.suffix in extensions))
    animation = [Path("Animation") / name for name in
                 ("AnimationSetup.cs", "setup.ps1", "manager.py", "scan_fh2.py", "known_fh2.json")]
    animation.extend(sorted(p.relative_to(ROOT) for p in (ROOT / "Animation/converter").glob("*.py")))
    if Path("Animation/converter/animator.py") not in animation:
        raise FileNotFoundError("Missing animation converter source.")
    source.extend(animation)
    with ZipFile(ASSET, "w", ZIP_DEFLATED, compresslevel=9) as z:
        z.write(DIST / "Install.exe", "Install.exe")
        z.write(DIST / "AnimationSetup.exe", "Animation/AnimationSetup.exe")
        for name in animation:
            z.write(ROOT / name, name)
        for name in [*docs, *licenses]:
            z.write(ROOT / name, name)
        for name in source:
            z.write(ROOT / name, Path("source") / name)
    with ZipFile(ASSET) as z:
        assert z.testzip() is None and len(z.namelist()) == len(set(z.namelist()))
    digest = hashlib.sha256(ASSET.read_bytes()).hexdigest()
    ASSET.with_suffix(".zip.sha256").write_text(f"{digest}  {ASSET.name}\n", encoding="ascii")
    print(f"{ASSET.name}  {digest}")


if __name__ == "__main__":
    build()
