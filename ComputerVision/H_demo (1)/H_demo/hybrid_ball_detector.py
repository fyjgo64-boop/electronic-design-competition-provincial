"""Traditional-CV and optical-flow fallback for the YOLO26 ball detector."""

import math

import cv2
import numpy as np
from maix import image

from ball_position import BallMeasurement, SOURCE_CIRCLE, SOURCE_FLOW, project_onto_axis


class HybridCvFallback:
    """Detect reflective full/partial circles and bridge at most three frames."""

    def __init__(self, width, height, axis_start, axis_end):
        self.width = int(width)
        self.height = int(height)
        self.axis_start = axis_start
        self.axis_end = axis_end
        self.pad = 24
        self.previous_gray = None
        self.flow_points = None
        self.flow_centre = None
        self.flow_radius = None
        self.flow_frames = 0

    def reset(self):
        self.previous_gray = None
        self.flow_points = None
        self.flow_centre = None
        self.flow_radius = None
        self.flow_frames = 0

    def _to_gray(self, frame):
        bgr = image.image2cv(frame, ensure_bgr=True, copy=True)
        return cv2.cvtColor(bgr, cv2.COLOR_BGR2GRAY)

    def _axis_y(self, x):
        x0, y0 = self.axis_start
        x1, y1 = self.axis_end
        if x1 == x0:
            return 0.5 * (y0 + y1)
        return y0 + (x - x0) * (y1 - y0) / float(x1 - x0)

    def _circle_score(self, gray, x, y, radius, axis_distance):
        y0 = max(0, int(y - radius - 2))
        y1 = min(self.height, int(y + radius + 3))
        x0 = max(0, int(x - radius - 2))
        x1 = min(self.width, int(x + radius + 3))
        patch = gray[y0:y1, x0:x1]
        texture = float(np.std(patch)) if patch.size else 0.0

        yy, xx = np.ogrid[y0:y1, x0:x1]
        distance = np.sqrt((xx - x) ** 2 + (yy - y) ** 2)
        inner = patch[distance <= max(2.0, radius * 0.55)]
        ring = patch[(distance >= radius * 0.82) & (distance <= radius * 1.25)]
        contrast = (
            abs(float(np.mean(inner)) - float(np.mean(ring)))
            if inner.size and ring.size
            else 0.0
        )
        axis_score = max(0.0, 1.0 - axis_distance / 22.0)
        radius_score = max(0.0, 1.0 - abs(radius - 11.0) / 10.0)
        return (
            0.35 * axis_score
            + 0.15 * radius_score
            + 0.25 * min(1.0, texture / 35.0)
            + 0.25 * min(1.0, contrast / 45.0)
        )

    def _find_circle(self, gray, expected):
        axis_mid_y = int(round(0.5 * (self.axis_start[1] + self.axis_end[1])))
        roi_top = max(0, axis_mid_y - 40)
        roi_bottom = min(self.height, axis_mid_y + 40)
        roi = cv2.GaussianBlur(gray[roi_top:roi_bottom, :], (5, 5), 1.2)
        padded = cv2.copyMakeBorder(
            roi, 0, 0, self.pad, self.pad, cv2.BORDER_REFLECT_101
        )
        circles = cv2.HoughCircles(
            padded,
            cv2.HOUGH_GRADIENT,
            1.2,
            22,
            param1=100,
            param2=18,
            minRadius=7,
            maxRadius=18,
        )
        if circles is None:
            return None

        best = None
        best_rank = -1e9
        for padded_x, local_y, radius in np.round(circles[0]).astype(int):
            x = float(padded_x - self.pad)
            y = float(local_y + roi_top)
            radius = float(radius)
            if not (-8.0 <= x <= self.width + 7.0):
                continue
            _, axis_distance = project_onto_axis(
                (x, y), self.axis_start, self.axis_end
            )
            if axis_distance > 22.0:
                continue
            score = self._circle_score(gray, x, y, radius, axis_distance)
            rank = score
            if expected is not None:
                distance = math.hypot(x - expected[0], y - expected[1])
                if distance > 85.0:
                    continue
                rank -= 0.55 * distance / 85.0
            if rank > best_rank:
                best_rank = rank
                best = BallMeasurement(
                    max(0.0, min(self.width - 1.0, x)),
                    y,
                    score,
                    SOURCE_CIRCLE,
                    radius=radius,
                )
        return best

    def _seed_flow(self, gray, measurement):
        mask = np.zeros_like(gray)
        radius = max(7, int(round(measurement.radius or 11.0)))
        cv2.circle(
            mask,
            (int(round(measurement.x)), int(round(measurement.y))),
            radius + 3,
            255,
            -1,
        )
        points = cv2.goodFeaturesToTrack(
            gray,
            maxCorners=18,
            qualityLevel=0.01,
            minDistance=2,
            mask=mask,
            blockSize=3,
        )
        self.flow_points = points if points is not None and len(points) >= 3 else None
        self.flow_centre = (measurement.x, measurement.y)
        self.flow_radius = float(radius)
        self.flow_frames = 0

    def _flow(self, gray, expected):
        if (
            self.previous_gray is None
            or self.flow_points is None
            or self.flow_centre is None
            or self.flow_frames >= 3
        ):
            return None
        criteria = (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 20, 0.02)
        nxt, status_f, error_f = cv2.calcOpticalFlowPyrLK(
            self.previous_gray,
            gray,
            self.flow_points,
            None,
            winSize=(21, 21),
            maxLevel=3,
            criteria=criteria,
        )
        if nxt is None or status_f is None:
            return None
        back, status_b, _ = cv2.calcOpticalFlowPyrLK(
            gray,
            self.previous_gray,
            nxt,
            None,
            winSize=(21, 21),
            maxLevel=3,
            criteria=criteria,
        )
        if back is None or status_b is None:
            return None
        old_xy = self.flow_points.reshape(-1, 2)
        new_xy = nxt.reshape(-1, 2)
        back_xy = back.reshape(-1, 2)
        valid = (
            status_f.reshape(-1).astype(bool)
            & status_b.reshape(-1).astype(bool)
            & (error_f.reshape(-1) <= 35.0)
            & (np.linalg.norm(old_xy - back_xy, axis=1) <= 1.5)
        )
        if int(np.count_nonzero(valid)) < 3:
            return None
        displacement = new_xy[valid] - old_xy[valid]
        median = np.median(displacement, axis=0)
        robust = np.linalg.norm(displacement - median, axis=1) <= 3.0
        if int(np.count_nonzero(robust)) < 3:
            return None
        displacement = displacement[robust]
        dx, dy = [float(v) for v in np.median(displacement, axis=0)]
        if abs(dx) > 48.0 or abs(dy) > 15.0:
            return None
        x = self.flow_centre[0] + dx
        y = self.flow_centre[1] + dy
        if not (0.0 <= x < self.width and 0.0 <= y < self.height):
            return None
        _, axis_distance = project_onto_axis((x, y), self.axis_start, self.axis_end)
        if axis_distance > 24.0:
            return None
        if expected is not None and math.hypot(x - expected[0], y - expected[1]) > 85.0:
            return None
        retained = int(np.count_nonzero(robust)) / float(len(old_xy))
        score = max(0.20, min(0.70, retained * (1.0 - 0.16 * self.flow_frames)))
        self.flow_frames += 1
        self.flow_points = new_xy[valid][robust].reshape(-1, 1, 2).astype(np.float32)
        self.flow_centre = (x, y)
        return BallMeasurement(x, y, score, SOURCE_FLOW, radius=self.flow_radius)

    def process(self, frame, yolo_measurement, expected):
        """Return YOLO unchanged, or a circle/flow fallback measurement."""
        gray = self._to_gray(frame)
        if yolo_measurement is not None:
            self._seed_flow(gray, yolo_measurement)
            result = yolo_measurement
        else:
            result = self._find_circle(gray, expected)
            if result is not None:
                self._seed_flow(gray, result)
            else:
                result = self._flow(gray, expected)
                if result is None:
                    self.flow_points = None
                    self.flow_centre = None
                    self.flow_radius = None
                    self.flow_frames = 0
        self.previous_gray = gray
        return result
