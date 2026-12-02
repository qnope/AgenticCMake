import pathlib
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parents[1] / "tools" / "count_includes.py"
DATA = HERE / "data"


def run_script(path):
    return subprocess.run([sys.executable, str(SCRIPT), str(path)],
                          capture_output=True, text=True)


def count_includes(tree):
    return run_script(DATA / tree)


class CountIncludesTest(unittest.TestCase):
    def test_clean_tree_exits_0_and_lists_each_file(self):
        result = count_includes("clean")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for name in ("core.cppm", "main_window.cppm", "model_test.cpp"):
            self.assertIn(name, result.stdout)
        for header in ("QString", "ui_main_window.h", "gtest/gtest.h",
                       "nlohmann/json.hpp", "unistd.h"):
            self.assertIn(header, result.stdout)

    def test_errno_header_is_allowed(self):
        result = count_includes("errno_allowed")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("errno.h", result.stdout)

    def test_qt_header_in_gui_module_exits_1_naming_the_file(self):
        result = count_includes("qt_in_gui")
        self.assertEqual(result.returncode, 1)
        self.assertIn("x.cppm", result.stdout + result.stderr)

    def test_standard_header_in_test_exits_1_naming_the_file(self):
        result = count_includes("std_in_test")
        self.assertEqual(result.returncode, 1)
        self.assertIn("x_test.cpp", result.stdout + result.stderr)

    def test_missing_path_exits_2_with_an_error(self):
        result = run_script(DATA / "does_not_exist")
        self.assertEqual(result.returncode, 2)
        self.assertIn("error", result.stderr)
        self.assertNotIn("total", result.stdout)

    def test_tree_without_source_files_exits_2_with_an_error(self):
        with tempfile.TemporaryDirectory() as tree:
            (pathlib.Path(tree) / "notes.txt").write_text("#include <QString>\n")
            result = run_script(tree)
        self.assertEqual(result.returncode, 2)
        self.assertIn("error", result.stderr)

    def test_build_specs_and_fixture_folders_are_not_scanned(self):
        forbidden = "#include <vector>\n"
        skipped = ("build/x.cpp", "build-debug/x.cpp", "cmake-build-release/x.cpp",
                   "out/x.cpp", "specs/f/x.cpp", "prototype/x.cpp",
                   ".worktrees/T1/x.cpp", "tests/tools/data/bad/x.cpp")
        with tempfile.TemporaryDirectory() as tree:
            root = pathlib.Path(tree)
            for relative in skipped:
                (root / relative).parent.mkdir(parents=True, exist_ok=True)
                (root / relative).write_text(forbidden)
            (root / "out" / "CMakeCache.txt").write_text("")
            (root / "src").mkdir()
            (root / "src" / "ok.cpp").write_text("#include <gtest/gtest.h>\n")
            result = run_script(tree)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("ok.cpp", result.stdout)
        self.assertNotIn("vector", result.stdout)


if __name__ == "__main__":
    unittest.main()
