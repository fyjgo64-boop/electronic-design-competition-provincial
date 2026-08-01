import pathlib
import sys
import unittest


sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

from ball_position import (  # noqa: E402
    BallMeasurement,
    BallTrackManager,
    SOURCE_CIRCLE,
    SOURCE_YOLO,
    position_from_pixel,
)


class FakeObject:
    class_id = 0

    def __init__(self, x, y, w=20, h=20, score=0.5):
        self.x, self.y, self.w, self.h, self.score = x, y, w, h, score


class BallPositionTests(unittest.TestCase):
    def make_tracker(self):
        return BallTrackManager((12, 89), (627, 89), 640, 160)

    def test_center_is_zero_and_endpoints_are_signed(self):
        self.assertAlmostEqual(
            position_from_pixel((319.5, 89), (12, 89), (627, 89), -12.5, 12.5)[0],
            0.0,
            places=6,
        )

    def test_low_score_acquires_only_after_existing_track(self):
        tracker = self.make_tracker()
        self.assertIsNone(tracker.select_yolo([FakeObject(300, 79, score=0.12)], 0))
        high = tracker.select_yolo([FakeObject(300, 79, score=0.50)], 10)
        self.assertIsNotNone(high)
        self.assertEqual(tracker.update(high, 10).validity, 1)
        low = tracker.select_yolo([FakeObject(310, 79, score=0.08)], 30)
        self.assertIsNotNone(low)

    def test_off_axis_false_positive_is_rejected(self):
        tracker = self.make_tracker()
        obj = FakeObject(300, 10, score=0.99)
        self.assertIsNone(tracker.select_yolo([obj], 0))

    def test_strong_yolo_can_reacquire_after_fast_position_jump(self):
        tracker = self.make_tracker()
        start = BallMeasurement(100, 89, 0.8, SOURCE_YOLO, radius=10)
        tracker.update(start, 0)

        # The 200 px jump models a short missed interval during a fast roll.
        strong = tracker.select_yolo([FakeObject(290, 79, score=0.55)], 30)
        self.assertIsNotNone(strong)
        self.assertEqual(tracker.update(strong, 30).validity, 1)

    def test_weak_yolo_cannot_make_large_track_jump(self):
        tracker = self.make_tracker()
        start = BallMeasurement(100, 89, 0.8, SOURCE_YOLO, radius=10)
        tracker.update(start, 0)
        self.assertIsNone(tracker.select_yolo([FakeObject(290, 79, score=0.08)], 30))

    def test_cv_requires_two_consistent_frames_to_acquire(self):
        tracker = self.make_tracker()
        a = BallMeasurement(638, 89, 0.95, SOURCE_CIRCLE, radius=14)
        self.assertEqual(tracker.update(a, 0).validity, 0)
        b = BallMeasurement(637, 89, 0.94, SOURCE_CIRCLE, radius=14)
        self.assertEqual(tracker.update(b, 20).validity, 1)

    def test_endpoint_circle_uses_partial_ball_acquisition_threshold(self):
        tracker = self.make_tracker()
        a = BallMeasurement(605, 89, 0.65, SOURCE_CIRCLE, radius=14)
        self.assertEqual(tracker.update(a, 0).validity, 0)
        b = BallMeasurement(606, 89, 0.65, SOURCE_CIRCLE, radius=14)
        self.assertEqual(tracker.update(b, 20).validity, 1)

    def test_same_moderate_circle_does_not_acquire_in_pipe_center(self):
        tracker = self.make_tracker()
        a = BallMeasurement(315, 89, 0.65, SOURCE_CIRCLE, radius=14)
        b = BallMeasurement(316, 89, 0.65, SOURCE_CIRCLE, radius=14)
        self.assertEqual(tracker.update(a, 0).validity, 0)
        self.assertEqual(tracker.update(b, 20).validity, 0)

    def test_short_dropout_is_predicted_then_becomes_lost(self):
        tracker = self.make_tracker()
        first = BallMeasurement(300, 89, 0.8, SOURCE_YOLO, radius=10)
        tracker.update(first, 0)
        second = BallMeasurement(320, 89, 0.8, SOURCE_YOLO, radius=10)
        tracker.update(second, 20)
        held = tracker.update(None, 100)
        self.assertEqual(held.validity, 2)
        self.assertGreater(held.x, 320)
        self.assertEqual(tracker.update(None, 250).validity, 0)


if __name__ == "__main__":
    unittest.main()
