#pragma once
// ---------------------------------------------------------------------------
// QrCodeWidget + QrPassDialog  (EXTRA - View)
// Renders a permit's QR token as a real, scannable QR code (Nayuki QR Code
// generator, MIT) and lets the holder display, print, save or share it
// (FR-15, FR-35, UR-VI-02/04).
// ---------------------------------------------------------------------------
#include <QDialog>
#include <QImage>
#include <QWidget>

class QrCodeWidget : public QWidget {
    Q_OBJECT
public:
    explicit QrCodeWidget(QWidget* parent = nullptr);

    void setText(const QString& text);
    QString text() const { return text_; }
    QSize sizeHint() const override { return {220, 220}; }

    // Renders `text` as a QR image with `pixelsPerModule` scale and a quiet zone.
    static QImage render(const QString& text, int pixelsPerModule = 8);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString text_;
};

class QrPassDialog : public QDialog {
    Q_OBJECT
public:
    QrPassDialog(const QString& title, const QString& qrText, const QString& details, QWidget* parent = nullptr);

private:
    void savePng();
    void print();
    void copyCode();

    QString qrText_;
    QString details_;
};
