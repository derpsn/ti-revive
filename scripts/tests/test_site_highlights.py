"""Tests for the "New in" box at the top of the website (scripts/site/build.py): it must vanish with the next version
instead of calling old features new, and its links must lead to a section that exists."""
import importlib.util
import os
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("sitebuild", os.path.join(HERE, "..", "site", "build.py"))
sitebuild = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sitebuild)


class Highlights(unittest.TestCase):
    def test_only_for_its_own_version(self):
        self.assertIn(f"New in {sitebuild.NEW_IN}", sitebuild.new_section(sitebuild.NEW_IN))
        self.assertEqual(sitebuild.new_section("99.0.0"), "")

    def test_links_and_pictures_exist(self):
        for anchor, image, *_ in sitebuild.NEW_ITEMS:
            self.assertIn(f'id="{anchor}"', sitebuild.features_section())
            self.assertIn(image, sitebuild.SHARED_IMAGES)


if __name__ == "__main__":
    unittest.main()
