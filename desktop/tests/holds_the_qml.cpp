// The components of the interface, one at a time, each alone in the window `Boot::run` opens.
//
// `crosses_the_seam.cpp` reaches a component through the screen that holds it: a case there
// pays for a whole screen, and a defect of the component itself is found by whoever happens
// to drive that screen with the key that shows it. What a key does to a pill, what a screen
// reader is told of a slider, what a select answers when it has nothing to choose are the
// component's, so they are held here, by the item.
//
// Each test names the thing that was once wrong and fails without the correction that
// followed it. Items are found by `objectName`, which the QML keeps for that.

#include "Boot.h"
#include "Preferences.h"

#include <QAccessible>
#include <QDBusConnection>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

/// A bus that goes nowhere: `Boot::run` wires the real notifier, and nothing here may land on
/// the desktop of whoever ran `ctest`.
QDBusConnection nowhere()
{
    return QDBusConnection(u"leaf-tests-speak-to-nobody"_s);
}

/// The window `Boot::run` loaded, shown and active — or null, for the caller to refuse.
QQuickWindow *shown(QQmlApplicationEngine &engine)
{
    Boot::run(engine, *qGuiApp, nowhere());
    if (engine.rootObjects().size() != 1)
        return nullptr;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window || !QTest::qWaitForWindowExposed(window))
        return nullptr;
    window->requestActivate();
    return QTest::qWaitForWindowActive(window) ? window : nullptr;
}

/// The key as a keyboard held down sends it from its second press on.
void holdDown(QQuickWindow *window, Qt::Key key)
{
    QKeyEvent repeated(QEvent::KeyPress, key, Qt::NoModifier, QString(), true, 1);
    QCoreApplication::sendEvent(window, &repeated);
}

QString spokenName(QObject *item)
{
    QAccessibleInterface *accessible = QAccessible::queryAccessibleInterface(item);
    return accessible ? accessible->text(QAccessible::Name) : QString();
}
} // namespace

/// One item under test, alone over the window.
struct Alone {
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    std::unique_ptr<QQuickItem> holder;

    bool open(const QByteArray &body)
    {
        window = shown(engine);
        if (!window)
            return false;
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nimport Leaf\n"
                          "Item { width: 600; height: 400; z: 1000\n" + body + "\n}\n",
                          QUrl());
        holder.reset(qobject_cast<QQuickItem *>(component.create()));
        if (!holder) {
            qWarning().noquote() << component.errorString();
            return false;
        }
        holder->setParentItem(window->contentItem());
        return true;
    }

    template<typename T = QQuickItem> T *named(const QString &name) const
    {
        return holder->findChild<T *>(name);
    }

    bool focus(QQuickItem *item) const
    {
        item->forceActiveFocus(Qt::TabFocusReason);
        return QTest::qWaitFor([item] { return item->hasActiveFocus(); });
    }
};

class HoldsTheQml : public QObject
{
    Q_OBJECT

    QTemporaryDir m_home;

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        qputenv("LEAF_UPDATE_CHECK", "off");
        QVERIFY(m_home.isValid());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.path());
        QQuickStyle::setStyle(u"Basic"_s);
    }

    void init()
    {
        QSettings(QSettings::IniFormat, QSettings::UserScope, u"Leaf"_s, u"preferences"_s).clear();
        qputenv("LEAF_ADDRESS", QByteArrayLiteral("http://127.0.0.1:1"));
        qputenv("LEAF_KEY", QByteArrayLiteral("8f3a92c1d4e5b6a7"));
    }

    void cleanup()
    {
        qunsetenv("LEAF_ADDRESS");
        qunsetenv("LEAF_KEY");
    }

    void a_pill_is_a_button_called_by_its_label()
    {
        Alone alone;
        QVERIFY(alone.open("Pill { objectName: \"pill\"; label: \"Non lues\" }"));
        QQuickItem *pill = alone.named(u"pill"_s);
        QVERIFY(pill);
        QAccessibleInterface *accessible = QAccessible::queryAccessibleInterface(pill);
        QVERIFY(accessible);
        QCOMPARE(accessible->role(), QAccessible::Button);
        QCOMPARE(accessible->text(QAccessible::Name), u"Non lues"_s);
        QVERIFY(accessible->state().focusable);
    }

    void a_pill_a_screen_reader_presses_says_so_as_the_pointer_does()
    {
        Alone alone;
        QVERIFY(alone.open("Pill { objectName: \"pill\"; label: \"x\"; property int n: 0;"
                           " onPressed: n++ }"));
        QQuickItem *pill = alone.named(u"pill"_s);
        auto *accessible = QAccessible::queryAccessibleInterface(pill);
        QVERIFY(accessible && accessible->actionInterface());
        accessible->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(pill->property("n").toInt(), 1);
    }

    void enter_on_a_pill_presses_it_once_however_long_it_is_held()
    {
        Alone alone;
        QVERIFY(alone.open("Pill { objectName: \"pill\"; label: \"x\"; property int n: 0;"
                           " onPressed: n++ }"));
        QQuickItem *pill = alone.named(u"pill"_s);
        QVERIFY(alone.focus(pill));
        QTest::keyPress(alone.window, Qt::Key_Return);
        holdDown(alone.window, Qt::Key_Return);
        holdDown(alone.window, Qt::Key_Return);
        QTest::keyRelease(alone.window, Qt::Key_Return);
        QCOMPARE(pill->property("n").toInt(), 1);
    }

    void a_bar_button_does_not_fire_again_for_a_key_held_down()
    {
        Alone alone;
        QVERIFY(alone.open("BarButton { objectName: \"bar\"; source: \"\"; label: \"x\";"
                           " property int n: 0; onTriggered: n++ }"));
        QQuickItem *bar = alone.named(u"bar"_s);
        QVERIFY(alone.focus(bar));
        QTest::keyPress(alone.window, Qt::Key_Space);
        holdDown(alone.window, Qt::Key_Space);
        holdDown(alone.window, Qt::Key_Space);
        QTest::keyRelease(alone.window, Qt::Key_Space);
        QCOMPARE(bar->property("n").toInt(), 1);
    }

    void a_select_with_nothing_to_choose_leads_nowhere()
    {
        // `% 0` is NaN, and `options[NaN]` threw on an order that had no work yet.
        Alone alone;
        QVERIFY(alone.open("LeafSelect { objectName: \"select\"; name: \"x\"; options: [];"
                           " chosen: -1 }"));
        QQuickItem *select = alone.named(u"select"_s);
        int led = 0;
        QVERIFY(QMetaObject::invokeMethod(select, "lead", Q_RETURN_ARG(int, led),
                                          Q_ARG(QString, u"a"_s)));
        QCOMPARE(led, -1);
    }

    void a_line_of_stops_is_walked_along_and_says_so_when_it_is_left()
    {
        Alone alone;
        QVERIFY(alone.open(
            "Rectangle { id: a; objectName: \"a\"; width: 10; height: 10; activeFocusOnTab: true }\n"
            "Rectangle { id: b; objectName: \"b\"; x: 20; width: 10; height: 10;"
            " activeFocusOnTab: true }\n"
            "RowWalk { id: walk; objectName: \"walk\"; property int past: 0;"
            " property bool forward: false;"
            " owner: Item { function stops() { return [a, b] } }\n"
            " onWentPast: wanted => { past++; forward = wanted } }"));
        QQuickItem *a = alone.named(u"a"_s);
        QQuickItem *b = alone.named(u"b"_s);
        auto *walk = alone.holder->findChild<QObject *>(u"walk"_s);
        QVERIFY(a && b && walk);
        // Whether the walk took the key; a walk that could not be called is a key not taken, and
        // the first `QVERIFY` on it says so.
        auto press = [walk](int key, int modifiers = 0) -> bool {
            QVariant took;
            const QVariant event = QVariantMap{{u"key"_s, key}, {u"modifiers"_s, modifiers}};
            const bool called = QMetaObject::invokeMethod(walk, "step", Q_RETURN_ARG(QVariant, took),
                                                          Q_ARG(QVariant, event));
            return called && took.toBool();
        };
        QVERIFY(alone.focus(a));
        QVERIFY(press(Qt::Key_Tab));
        QTRY_VERIFY(b->hasActiveFocus());
        QCOMPARE(walk->property("past").toInt(), 0);
        QVERIFY(press(Qt::Key_Tab));
        QCOMPARE(walk->property("past").toInt(), 1);
        QCOMPARE(walk->property("forward").toBool(), true);
        QVERIFY(press(Qt::Key_Tab, Qt::ShiftModifier));
        QTRY_VERIFY(a->hasActiveFocus());
        QVERIFY(press(Qt::Key_Up));
        QCOMPARE(walk->property("past").toInt(), 2);
        QCOMPARE(walk->property("forward").toBool(), false);
        QVERIFY(!press(Qt::Key_A));
    }

    void a_switch_does_not_travel_when_the_motion_is_to_have_none()
    {
        Alone alone;
        QVERIFY(alone.open("LeafSwitch { objectName: \"switch\"; label: \"x\" }"));
        QQuickItem *lever = alone.named(u"switch"_s);
        QVERIFY(lever);
        QCOMPARE(lever->property("travel").toInt(), 300);
        auto *preferences = qobject_cast<Preferences *>(
            alone.engine.singletonInstance<Preferences *>(qmlTypeId("Leaf", 1, 0, "Preferences")));
        QVERIFY(preferences);
        preferences->chooseMotion(PreferencesReading::Motion::Instant);
        QCOMPARE(lever->property("travel").toInt(), 0);
        QCOMPARE(lever->property("fill").toInt(), 0);
    }

    void the_calendar_says_the_first_of_the_month_in_the_words_of_the_application()
    {
        Alone alone;
        QVERIFY(alone.open("DateCalendar { objectName: \"calendar\"; words: Editing.words }"));
        auto *calendar = alone.named<QObject>(u"calendar"_s);
        QVERIFY(calendar);
        QString said;
        QVERIFY(QMetaObject::invokeMethod(
            calendar, "nameOf", Q_RETURN_ARG(QString, said),
            Q_ARG(QVariant, QDateTime(QDate(2026, 3, 1), QTime(12, 0)))));
        QVERIFY2(said.startsWith(u"1er "_s), qPrintable(said));
    }

    void a_field_of_words_says_its_hint_and_its_create_label_without_being_told()
    {
        Alone alone;
        QVERIFY(alone.open(
            "TokenField { objectName: \"tokens\"; name: \"Genres\" }\n"
            "Item { objectName: \"asked\"; property string list: Editing.words.list;"
            " property string create: Editing.words.create }"));
        QQuickItem *tokens = alone.named(u"tokens"_s);
        QQuickItem *asked = alone.named(u"asked"_s);
        QVERIFY(tokens && asked);
        QVERIFY(!asked->property("list").toString().isEmpty());
        QCOMPARE(tokens->property("hint").toString(), asked->property("list").toString());
        QCOMPARE(tokens->property("createLabel").toString(), asked->property("create").toString());
    }

    void a_toast_closes_with_the_word_fermer()
    {
        Alone alone;
        QVERIFY(alone.open("Item { objectName: \"asked\"; property string word: Toasts.closeLabel }"));
        QCOMPARE(alone.named(u"asked"_s)->property("word").toString(), u"Fermer"_s);
    }

    void a_step_slider_is_a_slider_a_screen_reader_can_move()
    {
        Alone alone;
        QVERIFY(alone.open("StepSlider { objectName: \"slider\"; label: \"Vitesse\"; value: 4;"
                           " width: 200; property int heard: -1; onMoved: step => heard = step }"));
        QQuickItem *slider = alone.named(u"slider"_s);
        QVERIFY(slider);
        QAccessibleInterface *accessible = QAccessible::queryAccessibleInterface(slider);
        QVERIFY(accessible && accessible->actionInterface());
        QCOMPARE(accessible->role(), QAccessible::Slider);
        QCOMPARE(spokenName(slider), u"Vitesse"_s);
        QCOMPARE(slider->property("from").toInt(), 0);
        QCOMPARE(slider->property("to").toInt(), 10);
        accessible->actionInterface()->doAction(QAccessibleActionInterface::increaseAction());
        QCOMPARE(slider->property("heard").toInt(), 5);
        accessible->actionInterface()->doAction(QAccessibleActionInterface::decreaseAction());
        QCOMPARE(slider->property("heard").toInt(), 3);
    }

    void a_reimport_aimed_at_is_forgotten_by_the_next_plain_import()
    {
        // « Réimporter X », closed, then a folder dropped on the window opened it titled
        // « Réimporter X » and sent the drop to the reimport.
        Alone alone;
        QVERIFY(alone.open("ImportDialog { objectName: \"import\" }"));
        auto *dialog = alone.named<QObject>(u"import"_s);
        QVERIFY(dialog);
        auto aimed = [dialog] {
            dialog->setProperty("aimKind", u"SERIES"_s);
            dialog->setProperty("aimId", u"albums"_s);
            dialog->setProperty("aimName", u"Albums"_s);
            dialog->setProperty("aimVolumes", 3);
        };
        auto forgotten = [dialog] {
            return dialog->property("aimKind").toString().isEmpty()
                   && dialog->property("aimId").toString().isEmpty()
                   && dialog->property("aimName").toString().isEmpty()
                   && dialog->property("aimVolumes").toInt() == 0;
        };
        aimed();
        QVERIFY(QMetaObject::invokeMethod(dialog, "aimAtNothing"));
        QVERIFY(forgotten());
        aimed();
        QVERIFY(QMetaObject::invokeMethod(dialog, "show"));
        QVERIFY(forgotten());
    }

    void bars_a_click_put_away_come_back_for_any_other_reason_and_the_hand_lets_go()
    {
        // `hiddenByHand` stayed true after a click had hidden the bars once: « À l'arrêt » and
        // « En remontant » never gave them back again.
        Alone alone;
        QVERIFY(alone.open("ReaderView { objectName: \"reader\"; width: 600; height: 400 }"));
        auto *view = alone.named<QObject>(u"reader"_s);
        QVERIFY(view);
        view->setProperty("barsShown", true);
        QVERIFY(QMetaObject::invokeMethod(view, "toggleTheBars"));
        QCOMPARE(view->property("barsShown").toBool(), false);
        QCOMPARE(view->property("hiddenByHand").toBool(), true);
        view->setProperty("barsShown", true);
        QCOMPARE(view->property("hiddenByHand").toBool(), false);
    }

    void the_chapter_buttons_of_the_strip_are_not_stops_when_there_is_no_chapter_to_go_to()
    {
        // A button that only looked tired was still a stop of the keys and an enabled button
        // to a screen reader.
        Alone alone;
        QVERIFY(alone.open("ReaderDock { objectName: \"dock\"; width: 600; height: 80 }"));
        QQuickItem *before = alone.named(u"reader-entry-backward"_s);
        QQuickItem *after = alone.named(u"reader-entry-forward"_s);
        QVERIFY(before && after);
        QCOMPARE(before->isEnabled(), false);
        QCOMPARE(after->isEnabled(), false);
        before->forceActiveFocus(Qt::TabFocusReason);
        QVERIFY(!before->hasActiveFocus());
    }
};

int main(int argc, char *argv[])
{
    // Before the application exists: a window of this test must never reach the display of
    // whoever runs it.
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qunsetenv("WAYLAND_DISPLAY");
    QGuiApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    HoldsTheQml tc;
    QTest::setMainSourcePath(__FILE__);
    return QTest::qExec(&tc, argc, argv);
}
#include "holds_the_qml.moc"
