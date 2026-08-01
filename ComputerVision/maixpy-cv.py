"""
MaixCAM2 traditional-CV steel-ball position detector.

Target:
    MaixCAM2 / MaixPy 4.12.x

Algorithm:
    camera image
      -> fixed coarse ROI
      -> Canny + HoughLinesP
      -> find two long, near-parallel groove edges
      -> Hough-circle candidates only between those edges
      -> appearance and temporal filtering
      -> pixel-to-mm conversion

Unlike the previous background-subtraction version, this program does not
need an empty-groove calibration image and does not lock camera exposure or
white balance. If two credible groove edges are absent, it reports
GROOVE_LOST and publishes no ball position.
"""

from maix import app, camera, display, image, time
import cv2
import math
import numpy as np


# ========================= CONFIG =========================

FRAME_W = 640
FRAME_H = 480
CV_FPS = 30

# Motion blur cannot be repaired by software. Leave 0 for automatic
# exposure. With sufficient added lighting, try 3000-5000 us.
MANUAL_EXPOSURE_US = 0

# Coarse search area. It should contain the whole groove but exclude the
# red cable above and most of the pen below.
ROI_X = 0
ROI_Y = 170
ROI_W = 640
ROI_H = 160

# Groove-edge detection.
CANNY_LOW = 55
CANNY_HIGH = 150
LINE_HOUGH_THRESHOLD = 45
LINE_MIN_LENGTH = 210
LINE_MAX_GAP = 45
LINE_MAX_ABS_SLOPE = 0.25
LINE_PAIR_MAX_SLOPE_DIFF = 0.12
GROOVE_HEIGHT_MIN = 28
GROOVE_HEIGHT_MAX = 95
GROOVE_HEIGHT_EXPECTED = 55
GROOVE_EDGE_MARGIN = 2
GROOVE_HOLD_FRAMES = 4
GROOVE_FILTER_ALPHA = 0.30
GROOVE_PAIR_TEMPORAL_WEIGHT = 5.0

# Steel-ball circle detection at 640x480.
BALL_RADIUS_MIN = 7
BALL_RADIUS_MAX = 24
CIRCLE_DP = 1.2
CIRCLE_MIN_DISTANCE = 26
CIRCLE_PARAM1 = 110

# Lower this if the ball is missed; raise it if false circles appear.
CIRCLE_PARAM2 = 16

# Camera-height estimate from the known steel-ball diameter.
#
# The installed lens is the 1/2.5-inch M12 2.8-12 mm varifocal model.
# At its minimum-magnification / 2.8 mm wide end, use 100 degrees only as
# a conservative initial horizontal-FOV estimate. Similar lenses can differ
# by roughly 10 degrees, and the MaixCAM2 ISP may crop the sensor.
#
# Lock the ZOOM ring after calibration. Turning the FOCUS ring is not a zoom
# adjustment, but focus changes and radius-detection error can still cause a
# small height change.
#
# For competition use, perform the one-point calibration described below:
#   1. Measure the vertical distance from lens optical centre to ball centre.
#   2. Keep the ball near the image centre and read its displayed diameter.
#   3. Fill both HEIGHT_REFERENCE_MM and HEIGHT_REFERENCE_DIAMETER_PX.
# When both are > 0, the calibrated ratio replaces the FOV approximation.
BALL_DIAMETER_MM = 10.0
CAMERA_HORIZONTAL_FOV_DEG = 100.0
CAMERA_TILT_FROM_VERTICAL_DEG = 0.0
HEIGHT_REFERENCE_MM = 0.0
HEIGHT_REFERENCE_DIAMETER_PX = 0.0

# Empirical one-point correction for the current fixed installation:
#   ruler-measured height / uncorrected visual estimate = 235 / 138.
# This remains valid only while the zoom ring, focus, resolution, crop and
# camera mounting stay unchanged. Set to 1.0 to return to raw FOV estimation.
HEIGHT_EMPIRICAL_SCALE = 235.0 / 138.0
HEIGHT_FILTER_ALPHA = 0.18
HEIGHT_MIN_MM = 40.0
HEIGHT_MAX_MM = 1000.0

# Appearance checks for a reflective ball.
BALL_EDGE_SUPPORT_MIN = 0.07
BALL_TEXTURE_MIN = 8.0
MIN_BALL_SCORE = 16.0
MAX_TRACK_DISTANCE_PX = 70
BALL_INSIDE_MARGIN_PX = 1

# Sparse pyramidal Lucas-Kanade optical flow is only a short fallback when
# motion blur makes Hough-circle detection miss a few frames. Every reliable
# circle detection reinitialises it, so optical-flow drift cannot accumulate.
ENABLE_OPTICAL_FLOW = True
FLOW_MAX_FALLBACK_FRAMES = 4
FLOW_MAX_CORNERS = 16
FLOW_MIN_POINTS = 3
FLOW_FEATURE_QUALITY = 0.01
FLOW_FEATURE_MIN_DISTANCE = 2
FLOW_WIN_SIZE = (21, 21)
FLOW_MAX_LEVEL = 3
FLOW_FB_MAX_ERROR_PX = 1.5
FLOW_LK_MAX_ERROR = 35.0
FLOW_MAX_STEP_X_PX = 45.0
FLOW_MAX_STEP_Y_PX = 16.0
FLOW_QUALITY_DECAY = 0.16

# Endpoint calibration. These are placeholders; measure again after the
# camera is rigidly installed.
# Three-point piecewise-linear calibration corrects moderate lens/perspective
# error better than a single left-to-right scale.
CALIB_LEFT_PX = 50
CALIB_CENTER_PX = 320
CALIB_RIGHT_PX = 590
GROOVE_LENGTH_MM = 600.0
CALIBRATION_MARGIN_PX = 12
REJECT_OUTSIDE_CALIBRATION = False

# Automatic temporal stabilisation. One Euro filtering suppresses static
# pixel jitter while automatically increasing bandwidth during real motion.
# These defaults are resolution/FPS independent and normally need no tuning.
AUTO_FILTER_MIN_CUTOFF_HZ = 0.65
AUTO_FILTER_SPEED_COEFFICIENT = 0.035
AUTO_FILTER_DERIVATIVE_CUTOFF_HZ = 1.0
AUTO_FILTER_RADIUS_MIN_CUTOFF_HZ = 0.45
AUTO_FILTER_RADIUS_SPEED_COEFFICIENT = 0.015
RADIUS_MEDIAN_WINDOW = 7
DISPLAY_RAW_CIRCLE = False

VELOCITY_FILTER_ALPHA = 0.25
RAW_POSITION_MEDIAN_WINDOW = 5
RAW_POSITION_OUTLIER_THRESHOLD_PX = 25.0
VELOCITY_WINDOW = 5
STATIC_VELOCITY_DEADBAND_MM_S = 4.0
FORGET_AFTER_LOST_FRAMES = 12
PRINT_INTERVAL_MS = 100

# Optional raw RTSP stream for Raspberry Pi.
ENABLE_RTSP = False
RTSP_W = 1280
RTSP_H = 720
RTSP_FPS = 25
RTSP_BITRATE = 2_500_000


# ======================= UTILITIES ========================

def clamp(value, low, high):
    return max(low, min(high, value))


class OneEuroFilter:
    """
    Speed-adaptive low-pass filter.

    At rest, cutoff stays low and rejects Hough-circle jitter. During fast
    motion, the derivative raises the cutoff automatically to reduce lag.
    """

    def __init__(
        self,
        min_cutoff_hz,
        speed_coefficient,
        derivative_cutoff_hz=1.0,
    ):
        self.min_cutoff_hz = float(min_cutoff_hz)
        self.speed_coefficient = float(speed_coefficient)
        self.derivative_cutoff_hz = float(derivative_cutoff_hz)
        self.reset()

    def reset(self):
        self.filtered_value = None
        self.previous_raw_value = None
        self.filtered_derivative = 0.0

    @staticmethod
    def alpha(cutoff_hz, dt_s):
        cutoff_hz = max(1e-4, float(cutoff_hz))
        dt_s = max(1e-4, float(dt_s))
        time_constant = 1.0 / (2.0 * math.pi * cutoff_hz)
        return 1.0 / (1.0 + time_constant / dt_s)

    def update(self, raw_value, dt_s):
        raw_value = float(raw_value)
        dt_s = clamp(float(dt_s), 1.0 / 120.0, 0.20)
        if self.filtered_value is None:
            self.filtered_value = raw_value
            self.previous_raw_value = raw_value
            self.filtered_derivative = 0.0
            return raw_value

        raw_derivative = (
            raw_value - self.previous_raw_value
        ) / dt_s
        derivative_alpha = self.alpha(
            self.derivative_cutoff_hz,
            dt_s,
        )
        self.filtered_derivative += derivative_alpha * (
            raw_derivative - self.filtered_derivative
        )

        dynamic_cutoff = (
            self.min_cutoff_hz
            + self.speed_coefficient * abs(self.filtered_derivative)
        )
        value_alpha = self.alpha(dynamic_cutoff, dt_s)
        self.filtered_value += value_alpha * (
            raw_value - self.filtered_value
        )
        self.previous_raw_value = raw_value
        return self.filtered_value


def auto_hysteresis(filtered_value, previous_output, radius_px, speed_px_s):
    """
    Freeze sub-pixel display/control jitter without blocking real motion.

    The dead band scales with the detected ball radius and shrinks
    automatically as speed rises. Outside the band the output follows
    continuously, so there is no large release jump.
    """
    filtered_value = float(filtered_value)
    if previous_output is None:
        return filtered_value

    base_band_px = clamp(0.07 * float(radius_px), 0.55, 1.50)
    motion_scale = 1.0 + abs(float(speed_px_s)) / 20.0
    dead_band_px = max(0.25, base_band_px / motion_scale)
    delta = filtered_value - float(previous_output)
    if abs(delta) <= dead_band_px:
        return float(previous_output)
    return filtered_value - math.copysign(dead_band_px, delta)


def pixel_to_mm(x_px):
    if not (
        CALIB_LEFT_PX < CALIB_CENTER_PX < CALIB_RIGHT_PX
    ):
        raise ValueError(
            "Calibration pixels must satisfy LEFT < CENTER < RIGHT"
        )

    half_length_mm = GROOVE_LENGTH_MM * 0.5
    x_px = float(x_px)

    if x_px <= CALIB_CENTER_PX:
        ratio = (
            (x_px - CALIB_LEFT_PX)
            / float(CALIB_CENTER_PX - CALIB_LEFT_PX)
        )
        return -half_length_mm + ratio * half_length_mm

    ratio = (
        (x_px - CALIB_CENTER_PX)
        / float(CALIB_RIGHT_PX - CALIB_CENTER_PX)
    )
    return ratio * half_length_mm


def in_calibrated_range(x_px):
    return (
        CALIB_LEFT_PX - CALIBRATION_MARGIN_PX
        <= x_px
        <= CALIB_RIGHT_PX + CALIBRATION_MARGIN_PX
    )


def estimate_camera_height_mm(radius_px):
    """
    Estimate vertical camera height from the apparent steel-ball diameter.

    The calibrated mode is preferred. The FOV mode uses a pinhole model and
    reports an approximation because lens distortion, cropping, ball diameter
    tolerance and Hough-radius error all affect the result.

    Return:
        height_mm, diameter_px, mode
        where mode is "CAL" for diameter calibration, "CAL1" for empirical
        scale calibration, or "EST" for the raw FOV estimate.
    """
    diameter_px = 2.0 * float(radius_px)
    if diameter_px <= 0.0:
        return None

    if (
        HEIGHT_REFERENCE_MM > 0.0
        and HEIGHT_REFERENCE_DIAMETER_PX > 0.0
    ):
        height_mm = (
            HEIGHT_REFERENCE_MM
            * HEIGHT_REFERENCE_DIAMETER_PX
            / diameter_px
        )
        mode = "CAL"
    else:
        half_fov_rad = math.radians(
            CAMERA_HORIZONTAL_FOV_DEG * 0.5
        )
        if half_fov_rad <= 0.0 or half_fov_rad >= math.pi * 0.5:
            return None
        focal_length_px = (
            FRAME_W * 0.5 / math.tan(half_fov_rad)
        )
        optical_distance_mm = (
            focal_length_px * BALL_DIAMETER_MM / diameter_px
        )
        height_mm = optical_distance_mm * math.cos(
            math.radians(CAMERA_TILT_FROM_VERTICAL_DEG)
        )
        if HEIGHT_EMPIRICAL_SCALE > 0.0:
            height_mm *= HEIGHT_EMPIRICAL_SCALE
            mode = "CAL1"
        else:
            mode = "EST"

    if not HEIGHT_MIN_MM <= height_mm <= HEIGHT_MAX_MM:
        return None
    return height_mm, diameter_px, mode


def estimate_velocity(history):
    """Least-squares velocity from recent (time_ms, position_mm) samples."""
    if len(history) < 3:
        return 0.0

    base_ms = history[0][0]
    times_s = [(sample[0] - base_ms) / 1000.0 for sample in history]
    positions = [sample[1] for sample in history]
    mean_t = sum(times_s) / len(times_s)
    mean_x = sum(positions) / len(positions)
    denominator = sum((value - mean_t) ** 2 for value in times_s)
    if denominator < 1e-8:
        return 0.0

    numerator = sum(
        (times_s[i] - mean_t) * (positions[i] - mean_x)
        for i in range(len(history))
    )
    return numerator / denominator


def line_y(line_model, x):
    """Return y for a line represented by (slope, intercept)."""
    return line_model[0] * float(x) + line_model[1]


def smooth_line(old_line, new_line):
    if old_line is None:
        return new_line
    alpha = GROOVE_FILTER_ALPHA
    return (
        old_line[0] + alpha * (new_line[0] - old_line[0]),
        old_line[1] + alpha * (new_line[1] - old_line[1]),
    )


def get_roi_and_gray(frame_bgr):
    roi = frame_bgr[
        ROI_Y:ROI_Y + ROI_H,
        ROI_X:ROI_X + ROI_W,
    ]
    if roi.shape[0] != ROI_H or roi.shape[1] != ROI_W:
        raise ValueError("ROI exceeds the camera image")
    gray = cv2.cvtColor(roi, cv2.COLOR_BGR2GRAY)
    gray = cv2.GaussianBlur(gray, (5, 5), 1.2)
    return roi, gray


def find_groove_edges(gray, previous_top=None, previous_bottom=None):
    """
    Find the best pair of long, near-parallel edges.

    Return:
        top_line, bottom_line, edges, horizontal_line_count
        where each line is (slope, intercept) in ROI coordinates.
    """
    edges = cv2.Canny(gray, CANNY_LOW, CANNY_HIGH)
    detected = cv2.HoughLinesP(
        edges,
        1,
        np.pi / 180.0,
        threshold=LINE_HOUGH_THRESHOLD,
        minLineLength=LINE_MIN_LENGTH,
        maxLineGap=LINE_MAX_GAP,
    )

    horizontal = []
    if detected is not None:
        for packed_line in detected:
            x1, y1, x2, y2 = [int(v) for v in packed_line[0]]
            dx = x2 - x1
            dy = y2 - y1
            if abs(dx) < 1:
                continue

            slope = float(dy) / float(dx)
            if abs(slope) > LINE_MAX_ABS_SLOPE:
                continue

            length = float(np.hypot(dx, dy))
            if length < LINE_MIN_LENGTH:
                continue

            intercept = float(y1) - slope * float(x1)
            horizontal.append(
                {
                    "model": (slope, intercept),
                    "length": length,
                    "points": (x1, y1, x2, y2),
                }
            )

    best_pair = None
    best_score = -1e9
    centre_x = ROI_W * 0.5

    for first_index in range(len(horizontal)):
        for second_index in range(first_index + 1, len(horizontal)):
            first = horizontal[first_index]
            second = horizontal[second_index]
            first_line = first["model"]
            second_line = second["model"]

            if (
                abs(first_line[0] - second_line[0])
                > LINE_PAIR_MAX_SLOPE_DIFF
            ):
                continue

            first_y = line_y(first_line, centre_x)
            second_y = line_y(second_line, centre_x)
            if first_y <= second_y:
                top = first_line
                bottom = second_line
                separation = second_y - first_y
            else:
                top = second_line
                bottom = first_line
                separation = first_y - second_y

            if (
                separation < GROOVE_HEIGHT_MIN
                or separation > GROOVE_HEIGHT_MAX
            ):
                continue

            # Long lines and the expected physical groove height are favoured.
            score = (
                first["length"]
                + second["length"]
                - 7.0 * abs(separation - GROOVE_HEIGHT_EXPECTED)
                - 350.0 * abs(first_line[0] - second_line[0])
            )

            # When multiple inner/outer groove edges are visible, remain on
            # the same physical pair instead of jumping between them.
            if previous_top is not None and previous_bottom is not None:
                previous_top_y = line_y(previous_top, centre_x)
                previous_bottom_y = line_y(previous_bottom, centre_x)
                candidate_top_y = min(first_y, second_y)
                candidate_bottom_y = max(first_y, second_y)
                score -= GROOVE_PAIR_TEMPORAL_WEIGHT * (
                    abs(candidate_top_y - previous_top_y)
                    + abs(candidate_bottom_y - previous_bottom_y)
                )

            if score > best_score:
                best_score = score
                best_pair = (top, bottom)

    if best_pair is None:
        return None, None, edges, len(horizontal)

    return best_pair[0], best_pair[1], edges, len(horizontal)


def edge_support_on_circle(edges, cx, cy, radius):
    ring = np.zeros_like(edges)
    cv2.circle(ring, (cx, cy), radius, 255, 2)
    ring_count = cv2.countNonZero(ring)
    if ring_count == 0:
        return 0.0
    supported = cv2.countNonZero(cv2.bitwise_and(edges, ring))
    return float(supported) / float(ring_count)


def circle_appearance_score(gray, edges, cx, cy, radius):
    """
    Reflective steel usually contains both a dark body/rim and a highlight.
    Measure its internal texture and contrast against a surrounding ring.
    """
    outer_radius = radius + 5
    x0 = max(0, cx - outer_radius)
    x1 = min(gray.shape[1], cx + outer_radius + 1)
    y0 = max(0, cy - outer_radius)
    y1 = min(gray.shape[0], cy + outer_radius + 1)
    patch = gray[y0:y1, x0:x1]
    if patch.size == 0:
        return None

    local_x = cx - x0
    local_y = cy - y0
    yy, xx = np.ogrid[:patch.shape[0], :patch.shape[1]]
    distance_sq = (xx - local_x) ** 2 + (yy - local_y) ** 2
    inner_mask = distance_sq <= max(1, radius - 2) ** 2
    outer_mask = (
        (distance_sq >= (radius + 1) ** 2)
        & (distance_sq <= outer_radius ** 2)
    )

    inner = patch[inner_mask]
    outer = patch[outer_mask]
    if inner.size < 10 or outer.size < 10:
        return None

    texture = float(inner.std())
    contrast = abs(float(inner.mean()) - float(outer.mean()))
    edge_support = edge_support_on_circle(edges, cx, cy, radius)
    return texture, contrast, edge_support


def find_ball(gray, edges, top_line, bottom_line, previous_x_roi):
    """
    Return (global_x, global_y, radius, quality, diagnostics), or None.
    """
    # Remove everything outside the detected groove before circle search.
    # The Hough detector therefore cannot nominate labels, holes or screws
    # elsewhere in the coarse ROI.
    lane_mask = np.zeros_like(gray)
    top_left = int(round(line_y(top_line, 0)))
    top_right = int(round(line_y(top_line, ROI_W - 1)))
    bottom_left = int(round(line_y(bottom_line, 0)))
    bottom_right = int(round(line_y(bottom_line, ROI_W - 1)))
    lane_polygon = np.array(
        [[
            [0, top_left],
            [ROI_W - 1, top_right],
            [ROI_W - 1, bottom_right],
            [0, bottom_left],
        ]],
        dtype=np.int32,
    )
    cv2.fillPoly(lane_mask, lane_polygon, 255)

    groove_gray = gray.copy()
    background_level = int(round(float(cv2.mean(gray, mask=lane_mask)[0])))
    groove_gray[lane_mask == 0] = background_level

    circles = cv2.HoughCircles(
        groove_gray,
        cv2.HOUGH_GRADIENT,
        dp=CIRCLE_DP,
        minDist=CIRCLE_MIN_DISTANCE,
        param1=CIRCLE_PARAM1,
        param2=CIRCLE_PARAM2,
        minRadius=BALL_RADIUS_MIN,
        maxRadius=BALL_RADIUS_MAX,
    )
    if circles is None:
        return None

    best = None
    best_score = -1e9

    for raw_circle in circles[0]:
        cx_float = float(raw_circle[0])
        cy_float = float(raw_circle[1])
        cx = int(round(cx_float))
        cy = int(round(cy_float))
        radius = int(round(float(raw_circle[2])))

        top_y = line_y(top_line, cx) + GROOVE_EDGE_MARGIN
        bottom_y = line_y(bottom_line, cx) - GROOVE_EDGE_MARGIN
        if (
            cy_float - radius - BALL_INSIDE_MARGIN_PX < top_y
            or cy_float + radius + BALL_INSIDE_MARGIN_PX > bottom_y
        ):
            continue

        appearance = circle_appearance_score(
            gray,
            edges,
            cx,
            cy,
            radius,
        )
        if appearance is None:
            continue

        texture, contrast, edge_support = appearance
        if texture < BALL_TEXTURE_MIN:
            continue
        if edge_support < BALL_EDGE_SUPPORT_MIN:
            continue

        groove_centre_y = 0.5 * (top_y + bottom_y)
        centre_penalty = abs(cy - groove_centre_y) * 0.10

        tracking_penalty = 0.0
        if previous_x_roi is not None:
            dx = abs(cx - previous_x_roi)
            tracking_penalty = min(dx, MAX_TRACK_DISTANCE_PX) * 0.04
            if dx > MAX_TRACK_DISTANCE_PX:
                tracking_penalty += 12.0

        score = (
            0.55 * texture
            + 0.35 * contrast
            + 35.0 * edge_support
            - centre_penalty
            - tracking_penalty
        )
        if score > best_score:
            best_score = score
            quality = clamp((score - MIN_BALL_SCORE) / 35.0, 0.0, 1.0)
            best = (
                ROI_X + cx_float,
                ROI_Y + cy_float,
                radius,
                quality,
                {
                    "score": score,
                    "texture": texture,
                    "contrast": contrast,
                    "edge": edge_support,
                },
            )

    if best is None or best_score < MIN_BALL_SCORE:
        return None
    return best


def seed_optical_flow_points(gray, cx, cy, radius):
    """Select Shi-Tomasi features only on the currently detected ball."""
    if not ENABLE_OPTICAL_FLOW:
        return None

    feature_mask = np.zeros_like(gray)
    cv2.circle(
        feature_mask,
        (int(round(cx)), int(round(cy))),
        int(radius + 3),
        255,
        -1,
    )
    points = cv2.goodFeaturesToTrack(
        gray,
        maxCorners=FLOW_MAX_CORNERS,
        qualityLevel=FLOW_FEATURE_QUALITY,
        minDistance=FLOW_FEATURE_MIN_DISTANCE,
        mask=feature_mask,
        blockSize=3,
        useHarrisDetector=False,
    )
    if points is None or len(points) < FLOW_MIN_POINTS:
        return None
    return points.astype(np.float32)


def track_ball_optical_flow(
    previous_gray,
    current_gray,
    previous_points,
    previous_centre,
    radius,
    top_line,
    bottom_line,
):
    """
    Track ball features for one frame with forward-backward LK validation.

    This function deliberately refuses large, vertical, or poorly reversible
    motion. Return None rather than letting optical-flow drift escape the
    physical groove.
    """
    if (
        not ENABLE_OPTICAL_FLOW
        or previous_gray is None
        or previous_points is None
        or previous_centre is None
        or radius is None
        or len(previous_points) < FLOW_MIN_POINTS
    ):
        return None

    lk_criteria = (
        cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT,
        20,
        0.02,
    )
    next_points, forward_status, forward_error = cv2.calcOpticalFlowPyrLK(
        previous_gray,
        current_gray,
        previous_points,
        None,
        winSize=FLOW_WIN_SIZE,
        maxLevel=FLOW_MAX_LEVEL,
        criteria=lk_criteria,
    )
    if next_points is None or forward_status is None:
        return None

    back_points, backward_status, _ = cv2.calcOpticalFlowPyrLK(
        current_gray,
        previous_gray,
        next_points,
        None,
        winSize=FLOW_WIN_SIZE,
        maxLevel=FLOW_MAX_LEVEL,
        criteria=lk_criteria,
    )
    if back_points is None or backward_status is None:
        return None

    old_xy = previous_points.reshape(-1, 2)
    new_xy = next_points.reshape(-1, 2)
    back_xy = back_points.reshape(-1, 2)
    status_forward = forward_status.reshape(-1).astype(bool)
    status_backward = backward_status.reshape(-1).astype(bool)
    error_forward = forward_error.reshape(-1)
    fb_error = np.linalg.norm(old_xy - back_xy, axis=1)

    valid = (
        status_forward
        & status_backward
        & (error_forward <= FLOW_LK_MAX_ERROR)
        & (fb_error <= FLOW_FB_MAX_ERROR_PX)
    )
    if int(np.count_nonzero(valid)) < FLOW_MIN_POINTS:
        return None

    valid_old = old_xy[valid]
    valid_new = new_xy[valid]
    displacement = valid_new - valid_old
    median_displacement = np.median(displacement, axis=0)

    # Remove feature points whose motion disagrees with the ball majority.
    disagreement = np.linalg.norm(
        displacement - median_displacement,
        axis=1,
    )
    robust = disagreement <= 3.0
    if int(np.count_nonzero(robust)) < FLOW_MIN_POINTS:
        return None

    valid_new = valid_new[robust]
    valid_fb_error = fb_error[valid][robust]
    displacement = displacement[robust]
    dx, dy = [float(v) for v in np.median(displacement, axis=0)]

    if abs(dx) > FLOW_MAX_STEP_X_PX or abs(dy) > FLOW_MAX_STEP_Y_PX:
        return None

    new_cx = float(previous_centre[0]) + dx
    new_cy = float(previous_centre[1]) + dy

    top_y = line_y(top_line, new_cx) + GROOVE_EDGE_MARGIN
    bottom_y = line_y(bottom_line, new_cx) - GROOVE_EDGE_MARGIN
    if (
        new_cx < 0
        or new_cx >= ROI_W
        or new_cy - radius - BALL_INSIDE_MARGIN_PX < top_y
        or new_cy + radius + BALL_INSIDE_MARGIN_PX > bottom_y
    ):
        return None

    retained_fraction = len(valid_new) / float(len(old_xy))
    mean_fb_error = float(valid_fb_error.mean())
    quality = clamp(
        0.75 * retained_fraction
        + 0.25 * (1.0 - mean_fb_error / FLOW_FB_MAX_ERROR_PX),
        0.0,
        1.0,
    )

    return {
        "centre": (new_cx, new_cy),
        "points": valid_new.reshape(-1, 1, 2).astype(np.float32),
        "quality": quality,
        "dx": dx,
        "dy": dy,
        "count": len(valid_new),
        "fb_error": mean_fb_error,
    }


def draw_line_model(frame, line_model, color, thickness=2):
    x0 = 0
    x1 = ROI_W - 1
    y0 = int(round(line_y(line_model, x0))) + ROI_Y
    y1 = int(round(line_y(line_model, x1))) + ROI_Y
    cv2.line(
        frame,
        (ROI_X + x0, y0),
        (ROI_X + x1, y1),
        color,
        thickness,
    )


def show_edge_inset(frame, edges):
    inset_w = 300
    inset_h = 84
    view = cv2.resize(edges, (inset_w, inset_h))
    view = cv2.cvtColor(view, cv2.COLOR_GRAY2BGR)
    top = FRAME_H - inset_h
    frame[top:FRAME_H, 0:inset_w] = view
    cv2.rectangle(frame, (0, top), (inset_w - 1, FRAME_H - 1), (0, 255, 255), 1)
    cv2.putText(
        frame,
        "EDGE MAP",
        (6, top + 18),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.45,
        (0, 255, 255),
        1,
    )


# ========================= STARTUP =========================

cam = camera.Camera(
    FRAME_W,
    FRAME_H,
    image.Format.FMT_BGR888,
    fps=CV_FPS,
    buff_num=2,
)
print(
    "CAMERA SENSOR:",
    camera.get_device_name(),
    "native_size:",
    camera.get_sensor_size(),
)
print(
    "HEIGHT MODEL: ball_d={:.1f}mm hfov~{:.1f}deg scale={:.4f}".format(
        BALL_DIAMETER_MM,
        CAMERA_HORIZONTAL_FOV_DEG,
        HEIGHT_EMPIRICAL_SCALE,
    )
)
if MANUAL_EXPOSURE_US > 0:
    cam.exposure(MANUAL_EXPOSURE_US)
    print("MANUAL EXPOSURE:", MANUAL_EXPOSURE_US, "us")
disp = display.Display()

rtsp_server = None
rtsp_camera = None
if ENABLE_RTSP:
    from maix import rtsp

    rtsp_camera = cam.add_channel(
        RTSP_W,
        RTSP_H,
        image.Format.FMT_YVU420SP,
        fps=RTSP_FPS,
        buff_num=2,
    )
    rtsp_server = rtsp.Rtsp(
        port=8554,
        fps=RTSP_FPS,
        bitrate=RTSP_BITRATE,
    )
    rtsp_server.bind_camera(rtsp_camera)
    rtsp_server.start()
    print("RTSP:", rtsp_server.get_url())


# ========================== LOOP ===========================

filtered_top_line = None
filtered_bottom_line = None
groove_lost_frames = 0

filtered_x = None
filtered_y = None
filtered_radius = None
stable_output_x = None
stable_output_y = None
stable_output_radius = None
filtered_velocity_mm_s = 0.0
filtered_height_mm = None
height_mode = "EST"
height_diameter_px = 0.0
position_history = []
raw_x_history = []
raw_radius_history = []
ball_lost_frames = 0

position_x_filter = OneEuroFilter(
    AUTO_FILTER_MIN_CUTOFF_HZ,
    AUTO_FILTER_SPEED_COEFFICIENT,
    AUTO_FILTER_DERIVATIVE_CUTOFF_HZ,
)
position_y_filter = OneEuroFilter(
    AUTO_FILTER_MIN_CUTOFF_HZ,
    AUTO_FILTER_SPEED_COEFFICIENT,
    AUTO_FILTER_DERIVATIVE_CUTOFF_HZ,
)
radius_filter = OneEuroFilter(
    AUTO_FILTER_RADIUS_MIN_CUTOFF_HZ,
    AUTO_FILTER_RADIUS_SPEED_COEFFICIENT,
    AUTO_FILTER_DERIVATIVE_CUTOFF_HZ,
)

# Optical-flow state is expressed in ROI coordinates and always belongs to
# previous_gray. A circle detection is the only source allowed to seed it.
previous_gray = None
flow_points = None
flow_centre = None
flow_radius = None
flow_fallback_frames = 0

last_frame_ms = time.ticks_ms()
last_print_ms = 0

while not app.need_exit():
    maix_img = cam.read()
    frame = image.image2cv(maix_img, ensure_bgr=False, copy=True)
    _, gray = get_roi_and_gray(frame)

    now_ms = time.ticks_ms()
    frame_dt_ms = max(1, now_ms - last_frame_ms)
    last_frame_ms = now_ms
    fps = 1000.0 / frame_dt_ms

    top_line, bottom_line, edges, horizontal_count = find_groove_edges(
        gray,
        filtered_top_line,
        filtered_bottom_line,
    )

    groove_held = False
    if top_line is not None and bottom_line is not None:
        filtered_top_line = smooth_line(filtered_top_line, top_line)
        filtered_bottom_line = smooth_line(filtered_bottom_line, bottom_line)
        groove_lost_frames = 0
    else:
        groove_lost_frames += 1
        if (
            filtered_top_line is not None
            and filtered_bottom_line is not None
            and groove_lost_frames <= GROOVE_HOLD_FRAMES
        ):
            groove_held = True
        else:
            filtered_top_line = None
            filtered_bottom_line = None

    cv2.rectangle(
        frame,
        (ROI_X, ROI_Y),
        (ROI_X + ROI_W - 1, ROI_Y + ROI_H - 1),
        (0, 255, 0),
        2,
    )
    cv2.line(
        frame,
        (CALIB_LEFT_PX, ROI_Y),
        (CALIB_LEFT_PX, ROI_Y + ROI_H),
        (255, 0, 0),
        1,
    )
    cv2.line(
        frame,
        (CALIB_RIGHT_PX, ROI_Y),
        (CALIB_RIGHT_PX, ROI_Y + ROI_H),
        (255, 0, 0),
        1,
    )
    cv2.line(
        frame,
        (CALIB_CENTER_PX, ROI_Y),
        (CALIB_CENTER_PX, ROI_Y + ROI_H),
        (0, 255, 255),
        1,
    )
    show_edge_inset(frame, edges)

    if filtered_top_line is None or filtered_bottom_line is None:
        filtered_x = None
        filtered_y = None
        filtered_radius = None
        stable_output_x = None
        stable_output_y = None
        stable_output_radius = None
        filtered_height_mm = None
        height_diameter_px = 0.0
        filtered_velocity_mm_s = 0.0
        position_history.clear()
        raw_x_history.clear()
        raw_radius_history.clear()
        ball_lost_frames = 0
        position_x_filter.reset()
        position_y_filter.reset()
        radius_filter.reset()
        flow_points = None
        flow_centre = None
        flow_radius = None
        flow_fallback_frames = 0

        cv2.putText(
            frame,
            "GROOVE LOST - NO BALL OUTPUT",
            (10, 30),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.68,
            (0, 0, 255),
            2,
        )
        cv2.putText(
            frame,
            "horizontal lines={}".format(horizontal_count),
            (10, 58),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.52,
            (0, 0, 255),
            1,
        )

        if now_ms - last_print_ms >= 500:
            print(
                "GROOVE_LOST,horizontal_lines={}".format(horizontal_count)
            )
            last_print_ms = now_ms

    else:
        line_color = (0, 165, 255) if groove_held else (255, 0, 255)
        draw_line_model(frame, filtered_top_line, line_color, 2)
        draw_line_model(frame, filtered_bottom_line, line_color, 2)

        previous_x_roi = None
        if filtered_x is not None:
            previous_x_roi = filtered_x - ROI_X

        result = find_ball(
            gray,
            edges,
            filtered_top_line,
            filtered_bottom_line,
            previous_x_roi,
        )
        measurement_source = "CIRCLE"

        if result is not None:
            circle_x, circle_y, circle_radius, _, _ = result
            circle_x_roi = float(circle_x) - ROI_X
            circle_y_roi = float(circle_y) - ROI_Y
            flow_points = seed_optical_flow_points(
                gray,
                circle_x_roi,
                circle_y_roi,
                circle_radius,
            )
            flow_centre = (circle_x_roi, circle_y_roi)
            flow_radius = circle_radius
            flow_fallback_frames = 0
        elif (
            ENABLE_OPTICAL_FLOW
            and flow_fallback_frames < FLOW_MAX_FALLBACK_FRAMES
        ):
            flow_result = track_ball_optical_flow(
                previous_gray,
                gray,
                flow_points,
                flow_centre,
                flow_radius,
                filtered_top_line,
                filtered_bottom_line,
            )
            if flow_result is not None:
                flow_fallback_frames += 1
                flow_points = flow_result["points"]
                flow_centre = flow_result["centre"]
                decayed_quality = flow_result["quality"] * max(
                    0.20,
                    1.0 - FLOW_QUALITY_DECAY * flow_fallback_frames,
                )
                result = (
                    ROI_X + flow_centre[0],
                    ROI_Y + flow_centre[1],
                    flow_radius,
                    decayed_quality,
                    {
                        "texture": 0.0,
                        "contrast": 0.0,
                        "edge": 0.0,
                        "flow_count": flow_result["count"],
                        "fb_error": flow_result["fb_error"],
                        "dx": flow_result["dx"],
                        "dy": flow_result["dy"],
                    },
                )
                measurement_source = "FLOW"
            else:
                flow_points = None
                flow_centre = None
                flow_radius = None
                flow_fallback_frames = 0

        if result is None:
            flow_points = None
            flow_centre = None
            flow_radius = None
            flow_fallback_frames = 0
            ball_lost_frames += 1
            cv2.putText(
                frame,
                "BALL LOST ({})".format(ball_lost_frames),
                (10, 30),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.72,
                (0, 0, 255),
                2,
            )
            cv2.putText(
                frame,
                "groove={} lines={}".format(
                    "HOLD" if groove_held else "OK",
                    horizontal_count,
                ),
                (10, 58),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.50,
                (0, 255, 255),
                1,
            )

            if ball_lost_frames > FORGET_AFTER_LOST_FRAMES:
                filtered_x = None
                filtered_y = None
                filtered_radius = None
                stable_output_x = None
                stable_output_y = None
                stable_output_radius = None
                filtered_height_mm = None
                height_diameter_px = 0.0
                filtered_velocity_mm_s = 0.0
                position_history.clear()
                raw_x_history.clear()
                raw_radius_history.clear()
                position_x_filter.reset()
                position_y_filter.reset()
                radius_filter.reset()

            if now_ms - last_print_ms >= 500:
                print(
                    "BALL_LOST,groove={},horizontal_lines={}".format(
                        "HOLD" if groove_held else "OK",
                        horizontal_count,
                    )
                )
                last_print_ms = now_ms

        else:
            raw_x, raw_y, radius, quality, diagnostics = result
            ball_lost_frames = 0

            measurement_x = float(raw_x)
            if measurement_source == "CIRCLE":
                raw_x_history.append(float(raw_x))
                if len(raw_x_history) > RAW_POSITION_MEDIAN_WINDOW:
                    raw_x_history.pop(0)
                median_x = float(np.median(raw_x_history))
                if (
                    abs(float(raw_x) - median_x)
                    > RAW_POSITION_OUTLIER_THRESHOLD_PX
                ):
                    measurement_x = median_x

                raw_radius_history.append(float(radius))
                if len(raw_radius_history) > RADIUS_MEDIAN_WINDOW:
                    raw_radius_history.pop(0)
                measurement_radius = float(
                    np.median(raw_radius_history)
                )
            else:
                measurement_radius = (
                    filtered_radius
                    if filtered_radius is not None
                    else float(radius)
                )

            dt_s = frame_dt_ms / 1000.0
            filtered_x = position_x_filter.update(
                measurement_x,
                dt_s,
            )
            filtered_y = position_y_filter.update(
                float(raw_y),
                dt_s,
            )
            filtered_radius = radius_filter.update(
                measurement_radius,
                dt_s,
            )
            stable_output_x = auto_hysteresis(
                filtered_x,
                stable_output_x,
                filtered_radius,
                position_x_filter.filtered_derivative,
            )
            stable_output_y = auto_hysteresis(
                filtered_y,
                stable_output_y,
                filtered_radius,
                position_y_filter.filtered_derivative,
            )
            stable_output_radius = auto_hysteresis(
                filtered_radius,
                stable_output_radius,
                filtered_radius,
                radius_filter.filtered_derivative,
            )

            # Optical flow carries the last reliable radius, so only a fresh
            # circle detection is allowed to update the height estimate.
            if measurement_source == "CIRCLE":
                height_result = estimate_camera_height_mm(
                    stable_output_radius
                )
                if height_result is not None:
                    raw_height_mm, height_diameter_px, height_mode = (
                        height_result
                    )
                    if filtered_height_mm is None:
                        filtered_height_mm = raw_height_mm
                    else:
                        filtered_height_mm += HEIGHT_FILTER_ALPHA * (
                            raw_height_mm - filtered_height_mm
                        )

            position_mm = pixel_to_mm(stable_output_x)
            calibrated = in_calibrated_range(stable_output_x)

            position_history.append((now_ms, position_mm))
            if len(position_history) > VELOCITY_WINDOW:
                position_history.pop(0)

            regression_velocity = estimate_velocity(position_history)
            filtered_velocity_mm_s += VELOCITY_FILTER_ALPHA * (
                regression_velocity - filtered_velocity_mm_s
            )
            if (
                abs(filtered_velocity_mm_s)
                < STATIC_VELOCITY_DEADBAND_MM_S
            ):
                filtered_velocity_mm_s = 0.0

            draw_x = int(round(stable_output_x))
            draw_y = int(round(stable_output_y))
            draw_radius = max(1, int(round(stable_output_radius)))
            draw_raw_x = int(round(raw_x))
            draw_raw_y = int(round(raw_y))
            circle_color = (
                (0, 0, 255)
                if measurement_source == "CIRCLE"
                else (0, 165, 255)
            )
            if DISPLAY_RAW_CIRCLE:
                cv2.circle(
                    frame,
                    (draw_raw_x, draw_raw_y),
                    int(radius),
                    (255, 255, 255),
                    1,
                )
            cv2.circle(
                frame,
                (draw_x, draw_y),
                draw_radius,
                circle_color,
                2,
            )
            cv2.circle(
                frame,
                (draw_x, draw_y),
                3,
                (0, 255, 255),
                -1,
            )
            if measurement_source == "FLOW" and flow_points is not None:
                for point in flow_points.reshape(-1, 2):
                    cv2.circle(
                        frame,
                        (
                            ROI_X + int(round(float(point[0]))),
                            ROI_Y + int(round(float(point[1]))),
                        ),
                        2,
                        (0, 255, 0),
                        -1,
                    )

            if calibrated:
                headline = "{} x={:+.1f} mm v={:+.1f} mm/s".format(
                    measurement_source,
                    position_mm,
                    filtered_velocity_mm_s,
                )
                headline_color = (0, 255, 255)
            else:
                headline = "{} OUTSIDE CAL x_px={:.1f}".format(
                    measurement_source,
                    stable_output_x,
                )
                headline_color = (0, 0, 255)

            cv2.putText(
                frame,
                headline,
                (10, 30),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.58,
                headline_color,
                2,
            )
            cv2.putText(
                frame,
                (
                    "r={:.1f} raw={} q={:.2f} tex={:.1f} edge={:.2f}".format(
                        stable_output_radius,
                        int(radius),
                        quality,
                        diagnostics["texture"],
                        diagnostics["edge"],
                    )
                    if measurement_source == "CIRCLE"
                    else "r={:.1f} q={:.2f} pts={} fb={:.2f} {}/{}".format(
                        stable_output_radius,
                        quality,
                        diagnostics["flow_count"],
                        diagnostics["fb_error"],
                        flow_fallback_frames,
                        FLOW_MAX_FALLBACK_FRAMES,
                    )
                ),
                (10, 58),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.48,
                (0, 255, 255),
                1,
            )
            if filtered_height_mm is not None:
                height_prefix = (
                    "H=" if height_mode.startswith("CAL") else "H~"
                )
                cv2.putText(
                    frame,
                    "{}{:.0f} mm  ball_d={:.1f}px ({})".format(
                        height_prefix,
                        filtered_height_mm,
                        height_diameter_px,
                        height_mode,
                    ),
                    (10, 84),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    0.50,
                    (255, 255, 0),
                    1,
                )

            publish = calibrated or not REJECT_OUTSIDE_CALIBRATION
            if publish and now_ms - last_print_ms >= PRINT_INTERVAL_MS:
                print(
                    "BALL,x_px={:.1f},x_mm={:.1f},v_mm_s={:.1f},"
                    "height_mm={},height_mode={},ball_d_px={:.1f},"
                    "quality={:.2f},source={},r={}".format(
                        stable_output_x,
                        position_mm,
                        filtered_velocity_mm_s,
                        (
                            "{:.1f}".format(filtered_height_mm)
                            if filtered_height_mm is not None
                            else "nan"
                        ),
                        height_mode,
                        height_diameter_px,
                        quality,
                        measurement_source.lower(),
                        stable_output_radius,
                    )
                )
                last_print_ms = now_ms
            elif not publish and now_ms - last_print_ms >= 500:
                print(
                    "BALL_OUT_OF_RANGE,x_px={:.1f}".format(
                        stable_output_x
                    )
                )
                last_print_ms = now_ms

    cv2.putText(
        frame,
        "FPS {:.1f}".format(fps),
        (FRAME_W - 112, 28),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.52,
        (0, 255, 0),
        1,
    )
    previous_gray = gray.copy()
    disp.show(image.cv2image(frame, bgr=True, copy=True))


if rtsp_server is not None:
    rtsp_server.stop()
