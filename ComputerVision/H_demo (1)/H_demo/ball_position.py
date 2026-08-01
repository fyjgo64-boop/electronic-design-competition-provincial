"""Geometry and low-latency state estimation for the H-task steel ball.

This module deliberately has no MaixPy dependency, so its gating and dropout
behaviour can be unit-tested on the PC before deployment.
"""

import math


SOURCE_LOST = "LOST"
SOURCE_YOLO = "YOLO"
SOURCE_CIRCLE = "CIRCLE"
SOURCE_FLOW = "FLOW"
SOURCE_PREDICTED = "PRED"


def clamp(value, low, high):
    return max(low, min(high, value))


def project_onto_axis(point, axis_start, axis_end):
    """Return normalized position and perpendicular distance to an image axis."""
    px, py = point
    x0, y0 = axis_start
    x1, y1 = axis_end
    dx = x1 - x0
    dy = y1 - y0
    length_squared = dx * dx + dy * dy
    if length_squared <= 0:
        raise ValueError("calibration endpoints must be different")
    ratio = ((px - x0) * dx + (py - y0) * dy) / float(length_squared)
    projected_x = x0 + ratio * dx
    projected_y = y0 + ratio * dy
    return ratio, math.hypot(px - projected_x, py - projected_y)


def axis_point(ratio, axis_start, axis_end):
    x0, y0 = axis_start
    x1, y1 = axis_end
    return (x0 + ratio * (x1 - x0), y0 + ratio * (y1 - y0))


def position_from_pixel(point, axis_start, axis_end, start_position_cm, end_position_cm):
    if start_position_cm == end_position_cm:
        raise ValueError("physical calibration positions must be different")
    ratio, distance = project_onto_axis(point, axis_start, axis_end)
    position_cm = start_position_cm + ratio * (end_position_cm - start_position_cm)
    return position_cm, ratio, distance


class BallMeasurement:
    """A detector-independent ball centre observation."""

    def __init__(self, x, y, score, source, radius=0.0, bbox=None):
        self.x = float(x)
        self.y = float(y)
        self.score = float(score)
        self.source = source
        self.radius = float(radius)
        self.bbox = bbox


class TrackResult:
    """Published result. validity: 0=lost, 1=measured, 2=short fallback."""

    def __init__(self):
        self.validity = 0
        self.source = SOURCE_LOST
        self.x = 0.0
        self.y = 0.0
        self.vx = 0.0
        self.vy = 0.0
        self.score = 0.0
        self.radius = 0.0
        self.age_ms = 0
        self.bbox = None


class AdaptiveAlphaBetaFilter:
    """Fast-on-motion alpha-beta filter with bounded velocity and prediction."""

    def __init__(
        self,
        alpha_slow=0.34,
        alpha_fast=0.92,
        beta_slow=0.015,
        beta_fast=0.16,
        fast_error_px=8.0,
        max_speed_px_s=2200.0,
    ):
        self.alpha_slow = float(alpha_slow)
        self.alpha_fast = float(alpha_fast)
        self.beta_slow = float(beta_slow)
        self.beta_fast = float(beta_fast)
        self.fast_error_px = float(fast_error_px)
        self.max_speed_px_s = float(max_speed_px_s)
        self.reset()

    def reset(self):
        self.x = None
        self.y = None
        self.vx = 0.0
        self.vy = 0.0
        self.state_ms = None

    def prediction(self, now_ms):
        if self.x is None or self.state_ms is None:
            return None
        dt = clamp((now_ms - self.state_ms) * 0.001, 0.0, 0.120)
        return (self.x + self.vx * dt, self.y + self.vy * dt)

    def update(self, measured_x, measured_y, now_ms):
        measured_x = float(measured_x)
        measured_y = float(measured_y)
        if self.x is None or self.state_ms is None or now_ms - self.state_ms > 350:
            self.x = measured_x
            self.y = measured_y
            self.vx = 0.0
            self.vy = 0.0
            self.state_ms = now_ms
            return self.x, self.y

        dt = clamp((now_ms - self.state_ms) * 0.001, 0.005, 0.100)
        predicted_x = self.x + self.vx * dt
        predicted_y = self.y + self.vy * dt
        error_x = measured_x - predicted_x
        error_y = measured_y - predicted_y
        error = math.hypot(error_x, error_y)
        motion = min(1.0, error / self.fast_error_px) ** 2
        alpha = self.alpha_slow + (self.alpha_fast - self.alpha_slow) * motion
        beta = self.beta_slow + (self.beta_fast - self.beta_slow) * motion

        self.x = predicted_x + alpha * error_x
        self.y = predicted_y + alpha * error_y
        self.vx = clamp(
            self.vx + beta * error_x / dt,
            -self.max_speed_px_s,
            self.max_speed_px_s,
        )
        self.vy = clamp(
            self.vy + beta * error_y / dt,
            -self.max_speed_px_s,
            self.max_speed_px_s,
        )
        self.state_ms = now_ms
        return self.x, self.y

    def advance(self, now_ms):
        predicted = self.prediction(now_ms)
        if predicted is None:
            return None
        self.x, self.y = predicted
        self.state_ms = now_ms
        return predicted


class BallTrackManager:
    """Geometry-gated detector fusion and bounded dropout bridging."""

    def __init__(
        self,
        axis_start,
        axis_end,
        image_width,
        image_height,
        yolo_acquire_score=0.22,
        yolo_track_score=0.07,
        yolo_reacquire_score=0.45,
        yolo_reacquire_gate_px=220.0,
        axis_gate_px=24.0,
        track_gate_px=58.0,
        hold_ms=180,
        reset_ms=320,
        cv_acquire_score=0.72,
        cv_endpoint_acquire_score=0.62,
        cv_endpoint_margin=0.10,
        cv_confirm_frames=2,
    ):
        self.axis_start = axis_start
        self.axis_end = axis_end
        self.image_width = int(image_width)
        self.image_height = int(image_height)
        self.yolo_acquire_score = float(yolo_acquire_score)
        self.yolo_track_score = float(yolo_track_score)
        self.yolo_reacquire_score = float(yolo_reacquire_score)
        self.yolo_reacquire_gate_px = float(yolo_reacquire_gate_px)
        self.axis_gate_px = float(axis_gate_px)
        self.track_gate_px = float(track_gate_px)
        self.hold_ms = int(hold_ms)
        self.reset_ms = int(reset_ms)
        self.cv_acquire_score = float(cv_acquire_score)
        self.cv_endpoint_acquire_score = float(cv_endpoint_acquire_score)
        self.cv_endpoint_margin = float(cv_endpoint_margin)
        self.cv_confirm_frames = int(cv_confirm_frames)
        self.filter = AdaptiveAlphaBetaFilter()
        self.last_measure_ms = None
        self.last_score = 0.0
        self.last_radius = 0.0
        self.last_bbox = None
        self.cv_pending = None
        self.cv_pending_count = 0

    def reset(self):
        self.filter.reset()
        self.last_measure_ms = None
        self.last_score = 0.0
        self.last_radius = 0.0
        self.last_bbox = None
        self.cv_pending = None
        self.cv_pending_count = 0

    def is_active(self, now_ms):
        return (
            self.filter.x is not None
            and self.last_measure_ms is not None
            and now_ms - self.last_measure_ms <= self.reset_ms
        )

    def expected_point(self, now_ms):
        if not self.is_active(now_ms):
            return None
        return self.filter.prediction(now_ms)

    def _valid_geometry(self, measurement):
        if not (-10.0 <= measurement.x <= self.image_width + 9.0):
            return False
        if not (0.0 <= measurement.y < self.image_height):
            return False
        _, axis_distance = project_onto_axis(
            (measurement.x, measurement.y), self.axis_start, self.axis_end
        )
        if axis_distance > self.axis_gate_px:
            return False
        if measurement.radius > 0.0 and not (3.0 <= measurement.radius <= 26.0):
            return False
        return True

    def _track_limit(self, measurement):
        """Allow a strong YOLO result to recover after fast motion/reversal.

        The normal gate stays deliberately narrow for low-confidence YOLO and
        traditional-CV candidates, so ruler ticks and pipe reflections cannot
        make the track jump.  A model result above the reacquisition threshold
        has already passed class, size and pipe-axis gates and may use a wider
        physically bounded gate.
        """
        speed_allowance = min(55.0, abs(self.filter.vx) * 0.045)
        limit = self.track_gate_px + speed_allowance
        if (
            measurement.source == SOURCE_YOLO
            and measurement.score >= self.yolo_reacquire_score
        ):
            limit = max(limit, self.yolo_reacquire_gate_px)
        return limit

    def select_yolo(self, objects, now_ms):
        expected = self.expected_point(now_ms)
        best = None
        best_rank = -1e9
        for obj in objects:
            if getattr(obj, "class_id", 0) != 0:
                continue
            if obj.w <= 0 or obj.h <= 0:
                continue
            aspect = obj.w / float(obj.h)
            area = obj.w * obj.h
            if not (0.32 <= aspect <= 3.10 and 28 <= area <= 2600):
                continue
            measurement = BallMeasurement(
                obj.x + obj.w * 0.5,
                obj.y + obj.h * 0.5,
                obj.score,
                SOURCE_YOLO,
                radius=0.25 * (obj.w + obj.h),
                bbox=(obj.x, obj.y, obj.w, obj.h),
            )
            if not self._valid_geometry(measurement):
                continue
            threshold = self.yolo_track_score if expected is not None else self.yolo_acquire_score
            if measurement.score < threshold:
                continue
            _, axis_distance = project_onto_axis(
                (measurement.x, measurement.y), self.axis_start, self.axis_end
            )
            track_distance = 0.0
            track_limit = self.track_gate_px
            if expected is not None:
                track_distance = math.hypot(
                    measurement.x - expected[0], measurement.y - expected[1]
                )
                track_limit = self._track_limit(measurement)
                if track_distance > track_limit:
                    continue
            rank = 2.2 * measurement.score - axis_distance / self.axis_gate_px
            if expected is not None:
                rank -= 0.65 * track_distance / max(1.0, track_limit)
            if rank > best_rank:
                best_rank = rank
                best = measurement
        return best

    def _accept_cv_acquisition(self, measurement):
        axis_ratio, _ = project_onto_axis(
            (measurement.x, measurement.y), self.axis_start, self.axis_end
        )
        near_endpoint = (
            axis_ratio <= self.cv_endpoint_margin
            or axis_ratio >= 1.0 - self.cv_endpoint_margin
        )
        threshold = (
            self.cv_endpoint_acquire_score if near_endpoint else self.cv_acquire_score
        )
        if measurement.score < threshold:
            self.cv_pending = None
            self.cv_pending_count = 0
            return False
        if self.cv_pending is None or math.hypot(
            measurement.x - self.cv_pending.x,
            measurement.y - self.cv_pending.y,
        ) > 14.0:
            self.cv_pending = measurement
            self.cv_pending_count = 1
            return self.cv_confirm_frames <= 1
        self.cv_pending = measurement
        self.cv_pending_count += 1
        return self.cv_pending_count >= self.cv_confirm_frames

    def accept_measurement(self, measurement, now_ms):
        if measurement is None or not self._valid_geometry(measurement):
            return None
        expected = self.expected_point(now_ms)
        if expected is None and measurement.source != SOURCE_YOLO:
            if not self._accept_cv_acquisition(measurement):
                return None
        elif expected is not None:
            distance = math.hypot(measurement.x - expected[0], measurement.y - expected[1])
            if distance > self._track_limit(measurement):
                return None
        self.cv_pending = None
        self.cv_pending_count = 0
        return measurement

    def update(self, measurement, now_ms):
        measurement = self.accept_measurement(measurement, now_ms)
        result = TrackResult()
        if measurement is not None:
            self.filter.update(measurement.x, measurement.y, now_ms)
            self.last_measure_ms = now_ms
            self.last_score = measurement.score
            self.last_radius = measurement.radius
            self.last_bbox = measurement.bbox
            result.validity = 2 if measurement.source == SOURCE_FLOW else 1
            result.source = measurement.source
        elif self.is_active(now_ms) and now_ms - self.last_measure_ms <= self.hold_ms:
            self.filter.advance(now_ms)
            result.validity = 2
            result.source = SOURCE_PREDICTED
        else:
            if self.last_measure_ms is not None and now_ms - self.last_measure_ms > self.reset_ms:
                self.reset()
            return result

        result.x = clamp(self.filter.x, 0.0, self.image_width - 1.0)
        result.y = clamp(self.filter.y, 0.0, self.image_height - 1.0)
        result.vx = self.filter.vx
        result.vy = self.filter.vy
        result.score = self.last_score
        result.radius = self.last_radius
        result.bbox = self.last_bbox
        result.age_ms = 0 if self.last_measure_ms is None else now_ms - self.last_measure_ms
        return result


def validate_calibration(axis_start, axis_end, start_position_cm, end_position_cm, width, height):
    if width <= 0 or height <= 0:
        raise ValueError("image dimensions must be positive")
    for name, point in (("start", axis_start), ("end", axis_end)):
        if not (0 <= point[0] < width and 0 <= point[1] < height):
            raise ValueError("{} calibration point is outside the image".format(name))
    position_from_pixel(axis_start, axis_start, axis_end, start_position_cm, end_position_cm)
