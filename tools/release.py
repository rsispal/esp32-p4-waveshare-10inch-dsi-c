"""Check a release tag and package the two ESP-IDF components."""
import argparse
from hashlib import sha256
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
from tempfile import TemporaryDirectory

import yaml

ROOT = Path(__file__).resolve().parents[1]
CORE = "esp32-p4-waveshare-10inch-dsi-c"
ADAPTER = "esp32-p4-waveshare-10inch-dsi-c-lvgl"
EXAMPLES = {CORE: "raw", ADAPTER: "lvgl"}
NUMBER = r"(?:0|[1-9][0-9]*)"


def manifest(path):
    return yaml.safe_load((path / "idf_component.yml").read_text())


def check(root, tag=None):
    version = manifest(root / "components" / CORE)["version"]
    if not re.fullmatch(rf"{NUMBER}\.{NUMBER}\.{NUMBER}", version):
        raise ValueError(f"Expected a stable X.Y.Z version, got {version!r}")
    if tag is not None and tag != "v" + version:
        raise ValueError(f"Expected tag v{version}, got {tag!r}")
    for name, example in EXAMPLES.items():
        directory = root / "components" / name
        data = manifest(directory)
        project = root / "examples" / example
        if data["version"] != version:
            raise ValueError(f"{name} must be version {version}")
        if data["repository_info"]["path"] != f"components/{name}":
            raise ValueError(f"Incorrect repository path for {name}")
        if name == ADAPTER:
            dep = data["dependencies"][f"rsispal/{CORE}"]
            if dep["version"] != "==" + version or dep["require"] != "public":
                raise ValueError("The adapter must publicly require the matching core")
        if manifest(project / "main")["dependencies"][f"rsispal/{name}"] != "==" + version:
            raise ValueError(f"Stale component dependency in {example}")
        if f'set(PROJECT_VER "{version}")' not in (project / "CMakeLists.txt").read_text().splitlines():
            raise ValueError(f"Stale PROJECT_VER in {example}")
    return version


def pack(root, version):
    output = root / "dist" / "release"
    output.mkdir(parents=True, exist_ok=False)
    sums = []
    with TemporaryDirectory() as tmp:
        for name, example in EXAMPLES.items():
            subprocess.run(["compote", "component", "pack", "--name", name, "--dest-dir", tmp],
                           cwd=root / "components" / name, check=True)
            stem = f"{name}_{version}"
            archive = Path(tmp) / f"{stem}.tgz"
            with tarfile.open(archive) as tgz:
                files = {Path(m.name).as_posix() for m in tgz if m.isfile()}
                required = {"CMakeLists.txt", "idf_component.yml", "README.md", "LICENSE", "NOTICE"}
                if not required <= files or not any(f.endswith(".c") for f in files):
                    raise ValueError(f"Incomplete component archive for {name}")
            with tarfile.open(Path(tmp) / f"{stem}_examples.tgz") as tgz:
                if not any(m.name.endswith(f"/{example}/main/main.c") for m in tgz):
                    raise ValueError(f"Missing {example} example")
            shutil.copyfile(archive, output / archive.name)
            sums.append(f"{sha256(archive.read_bytes()).hexdigest()}  {archive.name}\n")
    (output / "SHA256SUMS").write_text("".join(sums))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["check", "pack"])
    parser.add_argument("--tag")
    args = parser.parse_args()
    version = check(ROOT, args.tag)
    if args.command == "pack":
        pack(ROOT, version)
    print(f"Verified both components for v{version}")
