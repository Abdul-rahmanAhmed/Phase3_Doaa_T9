#pragma once
// ---------------------------------------------------------------------------
// ParkingMapWidget  (EXTRA - View)
// UR-CU-13 / FR-24: draws the campus parking map from the zones'
// coordinates, colouring each zone by availability; zones the user may not
// use are greyed out as "Restricted". Clicking a zone selects it; a route
// line is drawn when navigation is requested.
// ---------------------------------------------------------------------------
#include <QPointF>
#include <QString>
#include <QVector>
#include <QWidget>

class ParkingMapWidget : public QWidget {
    Q_OBJECT
public:
    struct ZoneMarker {
        QString zoneId;
        QString name;
        double latitude = 0;
        double longitude = 0;
        int available = 0;
        int capacity = 0;
        QString status;      // Available | Nearly Full | Full
        bool authorized = true;
        bool delayed = false;
    };
    struct Landmark {
        QString name;
        double latitude = 0;
        double longitude = 0;
    };

    explicit ParkingMapWidget(QWidget* parent = nullptr);

    void setData(const QVector<ZoneMarker>& zones, const QVector<Landmark>& landmarks);
    void setSelectedZone(const QString& zoneId);
    void showRoute(const QString& landmark, const QString& zoneId);
    void clearRoute();
    QString selectedZone() const { return selected_; }

    QSize sizeHint() const override { return {640, 440}; }

signals:
    void zoneClicked(const QString& zoneId);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    QPointF project(double latitude, double longitude) const;
    QRectF zoneRect(const ZoneMarker& zone) const;

    QVector<ZoneMarker> zones_;
    QVector<Landmark> landmarks_;
    QString selected_;
    QString routeFrom_;
    QString routeTo_;
    double minLat_ = 0, maxLat_ = 1, minLon_ = 0, maxLon_ = 1;
};
