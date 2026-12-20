import shutil
import tempfile
import unittest
from pathlib import Path

from release import ADAPTER, ROOT, check


class ReleaseTest(unittest.TestCase):
    def test_only_exact_stable_tag(self):
        tag = "v" + check(ROOT)
        self.assertEqual(check(ROOT, tag), tag[1:])
        for invalid in [tag[1:], "v01.0.0", tag + "-rc1", "v99.99.99", "v1.2", "v1.2.3/other"]:
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                check(ROOT, invalid)

    def test_reject_version_drift(self):
        version = check(ROOT)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for directory in ["components", "examples"]:
                shutil.copytree(ROOT / directory, root / directory,
                                ignore=shutil.ignore_patterns("build*", "managed_components"))
            for path, old in [
                (f"components/{ADAPTER}/idf_component.yml", "==" + version),
                ("examples/raw/main/idf_component.yml", "==" + version),
                ("examples/lvgl/CMakeLists.txt", version),
            ]:
                f = root / path
                original = f.read_text()
                f.write_text(original.replace(old, "99.99.99"))
                with self.subTest(path=path), self.assertRaises(ValueError):
                    check(root)
                f.write_text(original)
