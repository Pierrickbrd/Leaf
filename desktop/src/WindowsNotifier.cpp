#include "WindowsNotifier.h"

#include "Words.h"

#include <QAction>
#include <QCoreApplication>
#include <QIcon>
#include <QMenu>
#include <QSystemTrayIcon>

using namespace Qt::StringLiterals;

WindowsNotifier::WindowsNotifier(QObject *parent) : QObject(parent)
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;

    m_icon = std::make_unique<QSystemTrayIcon>(QIcon(u":/qt/qml/Leaf/assets/logos/leaf-dark.svg"_s));
    m_icon->setToolTip(u"Leaf"_s);

    // A menu owned by this object and not by the icon: the icon does not take ownership of
    // one, and a menu left behind would be destroyed after the application that drew it.
    m_menu = std::make_unique<QMenu>();
    connect(m_menu->addAction(Words::trayOpen()), &QAction::triggered, this,
            &WindowsNotifier::openRequested);
    connect(m_menu->addAction(Words::trayQuit()), &QAction::triggered, QCoreApplication::instance(),
            &QCoreApplication::quit);
    m_icon->setContextMenu(m_menu.get());

    // A click on the icon itself, as opposed to its menu, is « Ouvrir ».
    connect(m_icon.get(), &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            emit openRequested();
    });
    m_icon->show();
}

void WindowsNotifier::show(const QString &headline, const QString &detail)
{
    if (m_icon == nullptr || headline.isEmpty())
        return;
    m_icon->showMessage(headline, detail, m_icon->icon(), 5000);
}
