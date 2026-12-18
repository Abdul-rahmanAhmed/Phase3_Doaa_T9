#pragma once
// ---------------------------------------------------------------------------
// QrImageProvider  (EXTRA - mobile View support)
// "image://qr/<text>" in QML renders <text> as a scannable QR code, using the
// same Nayuki QR Code generator as the desktop app.
// ---------------------------------------------------------------------------
#include <QQuickImageProvider>

class QrImageProvider : public QQuickImageProvider {
public:
    QrImageProvider();
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
};
