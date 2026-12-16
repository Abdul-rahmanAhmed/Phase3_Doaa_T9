#include "ParkingMapWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

ParkingMapWidget::ParkingMapWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(480, 340);
    setMouseTracking(false);
}

void ParkingMapWidget::setData(const QVector<ZoneMarker>& zones, const QVector<Landmark>& landmarks) {
    zones_ = zones;
    landmarks_ = landmarks;
    bool first = true;
    auto include = [&](double lat, double lon) {
        if (first) {
            minLat_ = maxLat_ = lat;
            minLon_ = maxLon_ = lon;
            first = false;
        }
        minLat_ = std::min(minLat_, lat);
        maxLat_ = std::max(maxLat_, lat);
        minLon_ = std::min(minLon_, lon);
        maxLon_ = std::max(maxLon_, lon);
    };
    for (const auto& zone : zones_) include(zone.latitude, zone.longitude);
    for (const auto& landmark : landmarks_) include(landmark.latitude, landmark.longitude);
    const double padLat = std::max(0.0004, (maxLat_ - minLat_) * 0.15);
    const double padLon = std::max(0.0004, (maxLon_ - minLon_) * 0.15);
    minLat_ -= padLat;
    maxLat_ += padLat;
    minLon_ -= padLon;
    maxLon_ += padLon;
    update();
}

void ParkingMapWidget::setSelectedZone(const QString& zoneId) {
    selected_ = zoneId;
    update();
}

void ParkingMapWidget::showRoute(const QString& landmark, const QString& zoneId) {
    routeFrom_ = landmark;
    routeTo_ = zoneId;
    selected_ = zoneId;
    update();
}

void ParkingMapWidget::clearRoute() {
    routeFrom_.clear();
    routeTo_.clear();
    update();
}

QPointF ParkingMapWidget::project(double latitude, double longitude) const {
    const double x = (longitude - minLon_) / (maxLon_ - minLon_);
    const double y = 1.0 - (latitude - minLat_) / (maxLat_ - minLat_);
    return {20 + x * (width() - 40), 20 + y * (height() - 40)};
}

QRectF ParkingMapWidget::zoneRect(const ZoneMarker& zone) const {
    const QPointF centre = project(zone.latitude, zone.longitude);
    const double w = std::clamp(width() / 4.6, 110.0, 190.0);
    const double h = 62;
    return {centre.x() - w / 2, centre.y() - h / 2, w, h};
}

void ParkingMapWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // Campus ground and ring road.
    painter.fillRect(rect(), QColor(0xe8, 0xf1, 0xe4));
    painter.setPen(QPen(QColor(0xc9, 0xcf, 0xd6), 14, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(rect().adjusted(36, 36, -36, -36), 40, 40);
    painter.setPen(QPen(Qt::white, 1, Qt::DashLine));
    painter.drawRoundedRect(rect().adjusted(36, 36, -36, -36), 40, 40);

    // Route line (FR-24 navigation guidance).
    if (!routeFrom_.isEmpty() && !routeTo_.isEmpty()) {
        const auto landmark = std::find_if(landmarks_.begin(), landmarks_.end(),
                                           [this](const Landmark& l) { return l.name == routeFrom_; });
        const auto zone = std::find_if(zones_.begin(), zones_.end(),
                                       [this](const ZoneMarker& z) { return z.zoneId == routeTo_; });
        if (landmark != landmarks_.end() && zone != zones_.end()) {
            painter.setPen(QPen(QColor(0x1d, 0x6f, 0xa5), 4, Qt::DashLine, Qt::RoundCap));
            painter.drawLine(project(landmark->latitude, landmark->longitude), zoneRect(*zone).center());
        }
    }

    QFont small = font();
    small.setPointSizeF(font().pointSizeF() * 0.85);

    // Zones.
    for (const auto& zone : zones_) {
        const QRectF box = zoneRect(zone);
        QColor fill;
        if (!zone.authorized)
            fill = QColor(0xb8, 0xc2, 0xcf);
        else if (zone.status == "Full")
            fill = QColor(0xe5, 0x73, 0x73);
        else if (zone.status == "Nearly Full")
            fill = QColor(0xf2, 0xb1, 0x4c);
        else
            fill = QColor(0x5c, 0xb8, 0x7a);
        painter.setPen(QPen(zone.zoneId == selected_ ? QColor(0x12, 0x35, 0x5b) : fill.darker(130),
                            zone.zoneId == selected_ ? 3 : 1.5));
        painter.setBrush(fill);
        painter.drawRoundedRect(box, 8, 8);
        if (!zone.authorized) {
            painter.setBrush(QBrush(QColor(0x8a, 0x96, 0xa3), Qt::BDiagPattern));
            painter.drawRoundedRect(box, 8, 8);
        }

        painter.setPen(QColor(0x10, 0x1a, 0x26));
        QFont bold = font();
        bold.setBold(true);
        painter.setFont(bold);
        painter.drawText(box.adjusted(6, 4, -6, -36), Qt::AlignCenter | Qt::TextWordWrap, zone.name.section(" - ", 0, 0));
        painter.setFont(small);
        const QString line2 = zone.authorized ? QStringLiteral("%1 / %2 free").arg(zone.available).arg(zone.capacity)
                                              : QStringLiteral("Restricted");
        painter.drawText(box.adjusted(6, 22, -6, -18), Qt::AlignCenter, line2);
        const QString line3 = zone.delayed ? QStringLiteral("(!) Status delayed")
                                           : (zone.authorized ? zone.status : zone.name.section(" - ", 1));
        painter.drawText(box.adjusted(6, 40, -6, -2), Qt::AlignCenter, line3);
    }

    // Landmarks (drawn on top so their names stay readable).
    painter.setFont(small);
    for (const auto& landmark : landmarks_) {
        const QPointF point = project(landmark.latitude, landmark.longitude);
        painter.setPen(QPen(QColor(0x3e, 0x4c, 0x59), 1));
        painter.setBrush(landmark.name == routeFrom_ ? QColor(0x1d, 0x6f, 0xa5) : QColor(0x61, 0x6e, 0x7c));
        painter.drawEllipse(point, 6, 6);
        const QRectF labelRect = painter.fontMetrics().boundingRect(landmark.name).adjusted(-4, -1, 4, 1);
        const QRectF placed(point.x() - labelRect.width() / 2, point.y() + 8, labelRect.width(), labelRect.height());
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 200));
        painter.drawRoundedRect(placed, 3, 3);
        painter.setPen(QColor(0x3e, 0x4c, 0x59));
        painter.drawText(placed, Qt::AlignCenter, landmark.name);
    }

    // Legend.
    const QList<QPair<QColor, QString>> legend{{QColor(0x5c, 0xb8, 0x7a), "Available"},
                                               {QColor(0xf2, 0xb1, 0x4c), "Nearly full"},
                                               {QColor(0xe5, 0x73, 0x73), "Full"},
                                               {QColor(0xb8, 0xc2, 0xcf), "Not permitted"}};
    double x = 12;
    for (const auto& [color, label] : legend) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawRect(QRectF(x, height() - 20, 12, 12));
        painter.setPen(QColor(0x3e, 0x4c, 0x59));
        painter.drawText(QPointF(x + 16, height() - 10), label);
        x += 22 + painter.fontMetrics().horizontalAdvance(label);
    }
}

void ParkingMapWidget::mousePressEvent(QMouseEvent* event) {
    for (const auto& zone : zones_) {
        if (zoneRect(zone).contains(event->position())) {
            selected_ = zone.zoneId;
            update();
            emit zoneClicked(zone.zoneId);
            return;
        }
    }
}
