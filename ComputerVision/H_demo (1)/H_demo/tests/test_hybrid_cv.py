import pathlib
import sys
import types
import unittest

import cv2
import numpy as np


# hybrid_ball_detector only needs maix.image when converting a live frame.
sys.modules.setdefault("maix", types.SimpleNamespace(image=types.SimpleNamespace()))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

from hybrid_ball_detector import HybridCvFallback  # noqa: E402


class HybridCvTests(unittest.TestCase):
    def setUp(self):
        self.detector = HybridCvFallback(640, 160, (2, 89), (637, 89))

    def test_reflection_padding_recovers_right_edge_half_ball(self):
        gray = np.full((160, 640), 210, dtype=np.uint8)
        cv2.circle(gray, (639, 89), 14, 45, -1)
        cv2.circle(gray, (635, 85), 4, 245, -1)
        result = self.detector._find_circle(gray, None)
        self.assertIsNotNone(result)
        self.assertGreater(result.x, 630)
        self.assertLess(abs(result.y - 89), 5)
        self.assertGreater(result.score, 0.72)

    def test_off_axis_circle_is_not_published(self):
        gray = np.full((160, 640), 210, dtype=np.uint8)
        cv2.circle(gray, (320, 25), 12, 35, -1)
        self.assertIsNone(self.detector._find_circle(gray, None))


if __name__ == "__main__":
    unittest.main()
