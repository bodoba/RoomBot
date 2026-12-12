# *********************************************************************************** #
#                                                                                     #
#  Copyright (c) 2026 by Bodo Bauer <bb@bb-zone.com>                                  #
#                                                                                     #
#  This program is free software: you can redistribute it and/or modify               #
#  it under the terms of the GNU General Public License as published by               #
#  the Free Software Foundation, either version 3 of the License, or                  #
#  (at your option) any later version.                                                #
#                                                                                     #
#  This program is distributed in the hope that it will be useful,                    #
#  but WITHOUT ANY WARRANTY; without even the implied warranty of                     #
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the                      #
#  GNU General Public License for more details.                                       #
#                                                                                     #
#  You should have received a copy of the GNU General Public License                  #
#  along with this program.  If not, see <http://www.gnu.org/licenses/>.              #
# *********************************************************************************** #
"""Widget that shows video frames and keeps the aspect ratio."""

from typing import Dict, Optional

from PySide6.QtCore import QRectF, Qt
from PySide6.QtGui import QColor, QFont, QImage, QPainter, QPen, QPixmap
from PySide6.QtWidgets import QLabel, QSizePolicy

from gui.roomba_view import ULTRASONIC_LABELS, ultrasonic_color
from models import UltrasonicReadings

# Left-to-right order of the ultrasonic values in the overlay.
OVERLAY_ORDER = ("left", "front", "right")


class VideoView(QLabel):
    """Displays the most recent frame, scaled to the widget size.

    It only DISPLAYS images. All processing happens before, in VideoWorker.
    """

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setAlignment(Qt.AlignCenter)
        self.setMinimumSize(320, 240)
        # "Ignored" lets the user shrink the dock, even if the frame is big.
        self.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Ignored)
        self.setStyleSheet("background-color: black; color: #aaaaaa;")

        # Keep the original image so we can rescale it when the widget resizes.
        self._image = None
        self._readings: Dict[str, int] = {}     # distances drawn on the overlay
        self.show_message("Camera off")

    def show_message(self, text: str) -> None:
        """Show a text instead of video (e.g. 'Camera off')."""
        self._image = None
        self.clear()                    # Remove the old pixmap.
        self.setText(text)

    def show_image(self, image: QImage) -> None:
        """Show a new frame (called in the GUI thread through a signal)."""
        self._image = image
        self._update_pixmap()

    def set_ultrasonic_readings(
            self, readings: Optional[UltrasonicReadings]) -> None:
        """Set the distances drawn at the bottom of the video, or None."""
        distances = readings.distances if readings is not None else {}
        self._readings = {
            sensor_id: distance
            for sensor_id, distance in distances.items()
            if sensor_id in ULTRASONIC_LABELS and distance is not None
        }
        self._update_pixmap()

    def resizeEvent(self, event) -> None:
        """Rescale the current frame when the widget size changes."""
        super().resizeEvent(event)
        self._update_pixmap()

    def _update_pixmap(self) -> None:
        """Scale the stored image to the widget size, keeping its aspect ratio."""
        if self._image is None:
            return
        scaled = QPixmap.fromImage(self._image).scaled(
            self.size(), Qt.KeepAspectRatio, Qt.SmoothTransformation)
        self.setPixmap(self._draw_overlay(scaled))

    def _draw_overlay(self, pixmap: QPixmap) -> QPixmap:
        """Paint the ultrasonic distances along the bottom of the frame.

        Chips use the same colours as the robot view; sensors without a
        reading get no chip at all.
        """
        if not self._readings:
            return pixmap

        painter = QPainter(pixmap)
        painter.setRenderHint(QPainter.Antialiasing)
        painter.setFont(QFont("Helvetica", 10, QFont.Bold))
        metrics = painter.fontMetrics()
        height = metrics.height() + 8.0
        gap = 8.0
        margin = 10.0

        chips = []
        for sensor_id in OVERLAY_ORDER:
            distance = self._readings.get(sensor_id)
            if distance is not None:
                text = f"{ULTRASONIC_LABELS[sensor_id]} {distance} cm"
                width = metrics.horizontalAdvance(text) + 14.0
                chips.append((text, width, ultrasonic_color(distance)))

        total = sum(width for _, width, _ in chips)
        total += gap * max(0, len(chips) - 1)
        x = max(margin, (pixmap.width() - total) / 2.0)
        y = pixmap.height() - height - margin

        for text, width, color in chips:
            rect = QRectF(x, y, width, height)
            painter.setPen(QPen(color, 2))
            painter.setBrush(QColor(25, 25, 25, 200))
            painter.drawRoundedRect(rect, 5, 5)
            painter.setPen(color)
            painter.drawText(rect, Qt.AlignCenter, text)
            x += width + gap
        painter.end()
        return pixmap