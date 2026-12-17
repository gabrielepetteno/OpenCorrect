"""Check both packages and public links before sharing a release."""
from pathlib import Path
import plistlib
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
VERSION = "2.0.0"
BUILD = 4
PREVIEW = f"{VERSION}-preview.{BUILD}"
WINDOWS = f"OpenCorrect-{PREVIEW}-Windows-x64-Setup.exe"
MAC = f"OpenCorrect-{PREVIEW}-macOS-arm64.zip"
WINDOWS_RELEASE = "2.0.0-preview.3"
URL = f"https://github.com/gabrielepetteno/OpenCorrect/releases/download/v{WINDOWS_RELEASE}/"


# The Mac source can be built locally, but the latest downloadable
# Apple silicon ZIP and its checksum belong to the previous release.
MAC_RELEASE = "2.0.0-preview.2"
MAC_URL = f"https://github.com/gabrielepetteno/OpenCorrect/releases/download/v{MAC_RELEASE}/"
MAC_ZIP = f"OpenCorrect-{MAC_RELEASE}-macOS-arm64.zip"


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class CombinedRelease(unittest.TestCase):
    def test_windows(self):
        installer = read("packaging/CorrettoreItaliano.iss").splitlines()
        self.assertIn(f"AppVersion={PREVIEW}", installer)
        self.assertIn(f"OutputBaseFilename={WINDOWS[:-4]}", installer)
        resource = read("src/tray/resource.rc")
        self.assertIn(f'VALUE "ProductVersion", "{PREVIEW}"', resource)
        self.assertIn(f'VALUE "FileVersion", "{VERSION}.{BUILD}"', resource)
        for key in ("FILEVERSION", "PRODUCTVERSION"):
            self.assertIn(f"{key} {VERSION.replace('.', ',')},{BUILD}", resource.splitlines())
        self.assertIn(f"dist/{WINDOWS}", read(".github/workflows/build.yml"))

    def test_mac(self):
        info = plistlib.loads((ROOT / "macos/Info.plist").read_bytes())
        self.assertEqual(info["CFBundleShortVersionString"], VERSION)
        self.assertEqual(info["CFBundleVersion"], str(BUILD))
        self.assertIn(f"bundle={MAC}", read("macos/build.sh").splitlines())
        self.assertIn(f"dist/{MAC}", read(".github/workflows/macos.yml"))

    def test_guides(self):
        for name in ("README.md", "README.it.md"):
            links = re.findall(r"\]\(([^)]+)\)", read(name))
            for url in (URL + WINDOWS.replace(PREVIEW, WINDOWS_RELEASE), URL + "SHA256SUMS.txt", MAC_URL + MAC_ZIP, MAC_URL + "SHA256SUMS.txt"):
                with self.subTest(name=name, url=url):
                    self.assertIn(url, links)
            self.assertNotIn(URL + MAC, links)
            self.assertIn(PREVIEW, read(name))
            self.assertFalse(any(f"releases/download/v{PREVIEW}/" in link for link in links))
        for name in ("docs/INSTALL.md", "docs/INSTALL.it.md"):
            self.assertIn(MAC_ZIP, read(name))
            self.assertNotIn(MAC, read(name))
        for name in ("README.md", "README.it.md", "CONTRIBUTING.md", "SECURITY.md",
                     "macos/README.md", "docs/INSTALL.md", "docs/INSTALL.it.md"):
            doc = ROOT / name
            self.assertTrue(doc.is_file(), name)
            for link in re.findall(r"\]\(([^)]+)\)", read(name)):
                if "://" in link or link.startswith("#"):
                    continue
                path = (doc.parent / link.split("#")[0]).resolve()
                self.assertTrue(path.is_relative_to(ROOT) and path.exists(), f"{name} -> {link}")


if __name__ == "__main__":
    unittest.main()
