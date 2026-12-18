#include "QrImageProvider.h"

#include "qrcodegen/qrcodegen.hpp"

#include <QPainter>
#include <QUrl>

#include <algorithm>

using qrcodegen::QrCode;

QrImageProvider::QrImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage QrImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
    const QString text = QUrl::fromPercentEncoding(id.toUtf8());
    const int side = std::max(requestedSize.width(), requestedSize.height()) > 0
                         ? std::max(requestedSize.width(), requestedSize.height())
                         : 600;
    QImage image(side, side, QImage::Format_RGB32);
    image.fill(Qt::white);
    if (!text.isEmpty()) {
        const QrCode qr = QrCode::encodeText(text.toUtf8().constData(), QrCode::Ecc::MEDIUM);
        const int modules = qr.getSize() + 8;   // 4-module quiet zone on each side
        const double scale = static_cast<double>(side) / modules;
        QPainter painter(&image);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::black);
        for (int y = 0; y < qr.getSize(); ++y)
            for (int x = 0; x < qr.getSize(); ++x)
                if (qr.getModule(x, y))
                    painter.drawRect(QRectF((x + 4) * scale, (y + 4) * scale, scale + 0.5, scale + 0.5));
    }
    if (size) *size = image.size();
    return image;
}
