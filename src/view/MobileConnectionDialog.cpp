#include "MobileConnectionDialog.h"

#include "ApiRouter.h"
#include "MobileServer.h"
#include "ViewUtils.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStyle>
#include <QVBoxLayout>

#include <initializer_list>

using namespace ViewUtils;

MobileConnectionDialog::MobileConnectionDialog(MobileServer& server, ApiRouter& router, QWidget* parent)
    : QDialog(parent), server_(server), router_(router) {
    setWindowTitle(tr("Mobile app connection"));
    auto* layout = new QVBoxLayout(this);

    auto* title = new QLabel(tr("Connect the Erkenly mobile app"), this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);
    auto* intro = new QLabel(tr("Phones use this PC's data over your Wi-Fi: requests made on a phone appear here straight "
                                "away. The phone and this PC must be on the same Wi-Fi network, and this app must be "
                                "running. Windows may ask once to allow Erkenly through the firewall - choose Allow."),
                             this);
    intro->setObjectName("hint");
    intro->setWordWrap(true);
    intro->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    layout->addWidget(intro);

    status_ = new QLabel(this);
    layout->addWidget(status_);

    auto* card = new QFrame(this);
    card->setObjectName("card");
    auto* cardLayout = new QVBoxLayout(card);
    auto* addressTitle = new QLabel(tr("PC address (type it in the phone app):"), card);
    address_ = new QLabel(card);
    address_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    address_->setStyleSheet("font-size:15pt;font-weight:700;color:#12355b;");
    auto* codeTitle = new QLabel(tr("Pairing code:"), card);
    code_ = new QLabel(card);
    code_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    code_->setStyleSheet("font-size:22pt;font-weight:800;letter-spacing:4px;color:#12355b;");
    devices_ = new QLabel(card);
    for (QWidget* w : std::initializer_list<QWidget*>{addressTitle, address_, codeTitle, code_, devices_}) {
        w->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);   // never squash the big text
        cardLayout->addWidget(w);
    }
    layout->addWidget(card);

    auto* buttons = new QHBoxLayout();
    toggleButton_ = new QPushButton(this);
    auto* codeButton = new QPushButton(tr("New pairing code"), this);
    codeButton->setProperty("secondary", true);
    auto* close = new QPushButton(tr("Close"), this);
    close->setProperty("secondary", true);
    buttons->addWidget(toggleButton_);
    buttons->addWidget(codeButton);
    buttons->addStretch();
    buttons->addWidget(close);
    layout->addLayout(buttons);

    layout->addWidget(new QLabel(tr("Recent phone requests"), this));
    activity_ = new QListWidget(this);
    activity_->setMinimumHeight(140);
    activity_->addItems(server_.recentRequests());   // requests made before this window was opened
    layout->addWidget(activity_, 1);

    connect(toggleButton_, &QPushButton::clicked, this, &MobileConnectionDialog::toggle);
    connect(codeButton, &QPushButton::clicked, this, &MobileConnectionDialog::newCode);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    connect(&server_, &MobileServer::runningChanged, this, &MobileConnectionDialog::refresh);
    connect(&server_, &MobileServer::requestHandled, this, [this](const QString& line) {
        activity_->insertItem(0, line);
        while (activity_->count() > MobileServer::kMaxRecent) delete activity_->takeItem(activity_->count() - 1);
        refresh();
    });
    refresh();
    resize(qMax(600, sizeHint().width()), qMax(620, sizeHint().height()));
}

void MobileConnectionDialog::toggle() {
    QSettings settings;
    if (server_.isRunning()) {
        server_.stop();
        settings.setValue("mobile/enabled", false);
    } else if (server_.start()) {
        settings.setValue("mobile/enabled", true);
    } else {
        QMessageBox::warning(this, tr("Mobile app connection"),
                             tr("The connection could not be started: %1\nAnother program may be using port %2.")
                                 .arg(server_.lastError())
                                 .arg(MobileServer::kDefaultPort));
    }
    refresh();
}

void MobileConnectionDialog::newCode() {
    if (QMessageBox::question(this, tr("New pairing code"),
                              tr("Create a new pairing code? Phones paired with the old code will have to pair again.")) !=
        QMessageBox::Yes)
        return;
    router_.regeneratePairingCode();
    refresh();
}

void MobileConnectionDialog::refresh() {
    const bool running = server_.isRunning();
    setBanner(status_, running,
              running ? tr("ON - phones on this Wi-Fi can connect.") : tr("OFF - press \"Turn on\" to let phones connect."));
    toggleButton_->setText(running ? tr("Turn off") : tr("Turn on"));
    toggleButton_->setProperty("danger", running);
    toggleButton_->style()->unpolish(toggleButton_);
    toggleButton_->style()->polish(toggleButton_);
    const QStringList addresses = server_.addresses();
    address_->setText(addresses.isEmpty() ? tr("No network connection found - connect this PC to Wi-Fi.")
                                          : addresses.join("\n"));
    code_->setText(qs(router_.pairingCode()));
    devices_->setText(tr("Paired phones: %1").arg(router_.pairedDevices()));
}
