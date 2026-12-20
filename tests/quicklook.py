# SPDX-License-Identifier: GPL-2.0-or-later
"""Run with 64-bit Python after build/build64.bat to check the ImageViewer ABI."""

import ctypes as ct
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "test" / "data"


class QuickLookTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dll = ct.CDLL(str(ROOT / "build" / "x64" / "bin" / "exiv2.dll"))
        cls.dll.GetExif.argtypes = cls.dll.GetThumbnail.argtypes = [ct.c_wchar_p, ct.c_void_p]
        cls.dll.GetOrientation.argtypes = [ct.c_wchar_p]

    def read(self, function, path, terminator=b""):
        size = function(str(path), None)
        self.assertGreater(size, 0)
        buffer = ct.create_string_buffer(b"!" * (size + len(terminator) + 1))
        self.assertEqual(function(str(path), buffer), size)
        self.assertEqual(buffer.raw[size:], terminator + b"!\0")
        return buffer.raw[:size]

    def test_rotated_jpeg(self):
        path = DATA / "exiv2-bug2565.jpg"
        self.assertEqual(self.dll.GetOrientation(str(path)), 6)
        xml = ET.fromstring(self.read(self.dll.GetExif, path, b"\0"))
        self.assertEqual(xml.tag, "Exif")
        self.assertTrue(all(node.get("Label") for node in xml))
        self.assertEqual(len({node.tag for node in xml}), len(xml))
        self.assertEqual(xml.findtext("_.Size.Width"), "3024")
        self.assertEqual(xml.findtext("_.Size.Height"), "4032")
        self.assertEqual(xml.findtext("Exif.Image.Model"), "SM-G930V")
        self.assertEqual(xml.findtext("Exif.Image.DateTimeOriginal"), "2018:04:10 18:28:03")
        preview = self.read(self.dll.GetThumbnail, path)
        self.assertTrue(preview.startswith(b"\xff\xd8"))
        self.assertEqual(len(preview), 13544)
        self.assertIn(preview, path.read_bytes())

    def test_unicode_path_and_xml_escaping(self):
        with TemporaryDirectory() as folder:
            path = Path(folder) / "相机 📷.jpg"
            jpeg = (DATA / "exiv2-bug2565.jpg").read_bytes()
            path.write_bytes(jpeg.replace(b"SM-G930V", b"A&B <X>!", 1))
            xml = ET.fromstring(self.read(self.dll.GetExif, path, b"\0"))
            self.assertEqual(xml.findtext("Exif.Image.Model"), "A&B <X>!")

    def test_png_without_exif(self):
        path = DATA / "1343_empty.png"
        self.assertEqual(self.dll.GetOrientation(str(path)), 1)
        self.assertEqual(self.dll.GetThumbnail(str(path), None), -1)
        xml = ET.fromstring(self.read(self.dll.GetExif, path, b"\0"))
        self.assertEqual(xml.findtext("_.MIME"), "image/png")
        self.assertEqual(xml.findtext("_.Size.Width"), "200")
        self.assertEqual(xml.findtext("_.Size.Height"), "100")

    def test_invalid_input(self):
        for path in (None, "", str(DATA / "missing-file.jpg"), str(ROOT / "README.md")):
            self.assertEqual(self.dll.GetOrientation(path), 1)
            self.assertEqual(self.dll.GetExif(path, None), -1)
            self.assertEqual(self.dll.GetThumbnail(path, None), -1)


if __name__ == "__main__":
    unittest.main()
