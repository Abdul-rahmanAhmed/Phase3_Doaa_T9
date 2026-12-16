#include "QrCodeWidget.h"

#include "qrcodegen/qrcodegen.hpp"

#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

using qrcodegen::QrCode;

QrCodeWidget::QrCodeWidget(QWidget* parent) : QWidget(parent) { setMinimumSize(160, 160); }

void QrCodeWidget::setText(const QString& text) {
    text_ = text;
    update();
}

QImage QrCodeWidget::render(const QString& text, int pixelsPerModule) {
    const QrCode qr = QrCode::encodeText(text.toUtf8().constData(), QrCode::Ecc::MEDIUM);
    const int border = 4;
    const int size = (qr.getSize() + border * 2) * pixelsPerModule;
    QImage image(size, size, QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    for (int y = 0; y < qr.getSize(); ++y)
        for (int x = 0; x < qr.getSize(); ++x)
            if (qr.getModule(x, y))
                painter.drawRect((x + border) * pixelsPerModule, (y + border) * pixelsPerModule, pixelsPerModule,
                                 pixelsPerModule);
    return image;
}

void QrCodeWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), Qt::white);
    if (text_.isEmpty()) {
        painter.setPen(QColor(0x61, 0x6e, 0x7c));
        painter.drawText(rect(), Qt::AlignCenter | Qt::TextWordWrap, tr("No QR code"));
        return;
    }
    const QrCode qr = QrCode::encodeText(text_.toUtf8().constData(), QrCode::Ecc::MEDIUM);
    const int modules = qr.getSize() + 8;
    const double scale = std::min(width(), height()) / static_cast<double>(modules);
    const double offsetX = (width() - scale * modules) / 2.0 + 4 * scale;
    const double offsetY = (height() - scale * modules) / 2.0 + 4 * scale;
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    for (int y = 0; y < qr.getSize(); ++y)
        for (int x = 0; x < qr.getSize(); ++x)
            if (qr.getModule(x, y))
                painter.drawRect(QRectF(offsetX + x * scale, offsetY + y * scale, scale + 0.3, scale + 0.3));
}

// ------------------------------------------------------------- QrPassDialog --
QrPassDialog::QrPassDialog(const QString& title, const QString& qrText, const QString& details, QWidget* parent)
    : QDialog(parent), qrText_(qrText), details_(details) {
    setWindowTitle(title);
    auto* layout = new QVBoxLayout(this);

    auto* heading = new QLabel(title, this);
    heading->setObjectName("pageTitle");
    layout->addWidget(heading);

    auto* qr = new QrCodeWidget(this);
    qr->setText(qrText);
    qr->setMinimumSize(280, 280);
    layout->addWidget(qr, 1);

    auto* info = new QLabel(details, this);
    info->setObjectName("card");
    info->setWordWrap(true);
    info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(info);

    auto* buttons = new QHBoxLayout();
    auto* save = new QPushButton(tr("Save as image"), this);
    auto* printButton = new QPushButton(tr("Print"), this);
    auto* copy = new QPushButton(tr("Copy code (share)"), this);
    auto* close = new QPushButton(tr("Close"), this);
    close->setProperty("secondary", true);
    buttons->addWidget(save);
    buttons->addWidget(printButton);
    buttons->addWidget(copy);
    buttons->addStretch();
    buttons->addWidget(close);
    layout->addLayout(buttons);

    connect(save, &QPushButton::clicked, this, &QrPassDialog::savePng);
    connect(printButton, &QPushButton::clicked, this, &QrPassDialog::print);
    connect(copy, &QPushButton::clicked, this, &QrPassDialog::copyCode);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    resize(460, 600);
}

void QrPassDialog::savePng() {
    const QString path = QFileDialog::getSaveFileName(this, tr("Save QR pass"), windowTitle() + ".png", tr("PNG image (*.png)"));
    if (path.isEmpty()) return;
    if (QrCodeWidget::render(qrText_, 10).save(path))
        QMessageBox::information(this, tr("Saved"), tr("The QR pass was saved to\n%1").arg(path));
    else
        QMessageBox::warning(this, tr("Save failed"), tr("The file could not be written."));
}

void QrPassDialog::print() {
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dialog(&printer, this);
    if (dialog.exec() != QDialog::Accepted) return;
    QPainter painter(&printer);
    const QRect page = painter.viewport();
    const QImage image = QrCodeWidget::render(qrText_, 20);
    const int side = std::min(page.width(), page.height()) / 2;
    painter.drawText(QRect(0, 0, page.width(), page.height() / 10), Qt::AlignCenter, windowTitle());
    painter.drawImage(QRect((page.width() - side) / 2, page.height() / 10, side, side), image);
    painter.drawText(QRect(page.width() / 10, page.height() / 10 + side + 50, page.width() * 8 / 10, page.height() / 3),
                     Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap, details_);
}

void QrPassDialog::copyCode() {
    QApplication::clipboard()->setText(qrText_);
    QMessageBox::information(this, tr("Copied"), tr("The pass code was copied to the clipboard so it can be shared."));
}
