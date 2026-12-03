#pragma once

// The same event, escalated to the desktop — on Windows, where the bus `Notifier` speaks on
// does not exist. A notification there is shown by the application's own icon in the
// notification area, so the icon is what this class is: it is drawn for as long as the
// application runs, offers « Ouvrir » and « Quitter », and puts a bubble beside itself when
// it is handed one.
//
// **Nothing breaks when there is no tray.** A session that has none, or one whose user hid
// the icon: `isSystemTrayAvailable` says so, `show` does nothing, and the application knows no
// more about it than that. It is a courtesy, not a feature anything depends on — the same
// promise `Notifier` makes, and kept the same way.
//
// It decides nothing. Whether an event deserves the desktop is `Toasts`'s business.

#include <QMenu>
#include <QObject>
#include <QString>
#include <QSystemTrayIcon>

#include <memory>

class QSystemTrayIcon;

class WindowsNotifier : public QObject
{
    Q_OBJECT

public:
    explicit WindowsNotifier(QObject *parent = nullptr);
    ~WindowsNotifier() override = default;

    /// Puts a bubble beside the icon: the headline, then the detail.
    void show(const QString &headline, const QString &detail);

    /// Whether the icon was put in the notification area. False when the session has none.
    bool reachable() const { return m_icon != nullptr; }

signals:
    /// « Ouvrir » was chosen, or the icon was clicked: the window should come to the front.
    void openRequested();

private:
    // The menu is declared first so that the icon, which points at it, goes first.
    std::unique_ptr<QMenu> m_menu;
    std::unique_ptr<QSystemTrayIcon> m_icon;
};
