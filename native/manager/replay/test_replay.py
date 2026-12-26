"""Run with Manager's host Python after building the replay executable."""
from io import StringIO
from pathlib import Path
import subprocess
import sys
import unittest

from PIL import Image, ImageChops

from replay import BUILD, HEADER, commands


class ReplayTests(unittest.TestCase):
    def test_response_boundary(self):
        source = StringIO(",".join(HEADER) + "\n0,50,rpm,1000,gateway\n")
        self.assertEqual(list(commands(source, [51, 50, 49, 50])),
                         ["frame 49", "sample 50 0 1 1000.0 gateway", "frame 50", "frame 51"])

    def test_bad_input(self):
        for line in ("-1,80,rpm,0,most", "51,50,rpm,0,most", "100,200,rpm,NaN,most",
                     "50,60,pedal_pct,125,most", "50,60,mystery,1,most",
                     "50,60,rpm,1,other", "0,50,rpm,1,most\n49,70,rpm,2,most"):
            with self.subTest(line=line), self.assertRaises(ValueError):
                list(commands(StringIO(",".join(HEADER) + "\n" + line), [100]))

    def test_host_frames(self):
        here = Path(__file__).resolve().parent
        subprocess.run([sys.executable, here/"replay.py", here/"example.csv",
                        "800", "1825", "1826", "2500", "4800"], check=True, stdout=subprocess.DEVNULL)
        for ms, name in [(800, "live"), (2500, "live-busy")]:
            with Image.open(BUILD/f"overview-{ms}.png") as image, \
                    Image.open(here.parents[2]/f"docs/gallery/manager/{name}.png") as expected:
                self.assertEqual(image.size, (1280, 480))
                diff = ImageChops.difference(image, expected)
                self.assertIsNone(diff.crop((0, 0, 1280, 426)).getbbox())
                self.assertIsNone(diff.crop((0, 426, 920, 480)).getbbox())
                self.assertIsNotNone(diff.getbbox())  # replay watermark

        def crop(ms, page, box):
            with Image.open(BUILD/f"{page}-{ms}.png") as image:
                return image.crop(box).tobytes()

        boost = (24, 50, 405, 409)
        self.assertNotEqual(crop(1825, "overview", boost), crop(1826, "overview", boost))
        self.assertEqual(crop(1826, "overview", boost), crop(2500, "overview", boost))
        self.assertNotEqual(crop(4800, "overview", boost), crop(2500, "overview", boost))
        state = (500, 118, 620, 151)
        self.assertEqual(crop(4800, "signals", state), crop(800, "signals", state))
        self.assertNotEqual(crop(1826, "signals", state), crop(800, "signals", state))


if __name__ == "__main__":
    unittest.main()
