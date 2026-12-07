#include "crosses_the_seam.h"

using Qt::Literals::StringLiterals::operator""_s;


/// The settings page stacked in one column (a narrow window) was as tall as the taller card of
/// the two plus a gap, which cut the last `min(acted, observed)` pixels out of the scroll: the
/// Export card of the general tab was clipped. Held at 800 × 560, where the columns stack, on
/// the two tabs that fill both of them.
void CrossesTheSeam::the_stacked_settings_page_is_as_tall_as_both_columns_together()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = seatedAsPrincipal([](const QByteArray &) {
        return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    window->resize(800, 560);
    QVERIFY(laidOut(window));
    for (const QString &section : {u"general"_s, u"library"_s}) {
        QQuickItem *view = settingsOn(engine, window, section);
        QVERIFY2(view, qPrintable(section));
        QVERIFY(laidOut(window));
        QQuickItem *acted = itemNamed(view, u"settings-actions"_s);
        QQuickItem *observed = itemNamed(view, u"settings-state"_s);
        QQuickItem *page = itemNamed(view, u"settings-page"_s);
        QVERIFY2(acted && observed && page, qPrintable(section));
        // Stacked: the second stands under the first, and the page holds both.
        QVERIFY2(observed->y() >= acted->height(), qPrintable(section));
        if (observed->height() > 0) {
            QVERIFY2(page->height() >= acted->height() + observed->height(),
                     qPrintable(u"%1: page %2 under %3 + %4"_s.arg(section).arg(page->height())
                                    .arg(acted->height()).arg(observed->height())));
        }
    }
}


/// Left and Right at the end of a text belong to the field, whichever field it is. The window's
/// walk spared only the search field: the volume search and the rename field of the settings
/// lost the caret to the walk of the page. A bare field stands over the settings, which is
/// where the walk is the window's, and takes the key at either end of its text.
void CrossesTheSeam::left_and_right_stay_with_any_field_that_is_typed_in()
{
    Pretend pretend;
    QVERIFY(pretend.listen(QHostAddress::LocalHost));
    pretend.answerFor = seatedAsPrincipal([](const QByteArray &) {
        return aReply(200, QByteArrayLiteral("application/json"), aPage({}));
    });
    qputenv("LEAF_ADDRESS",
            u"http://127.0.0.1:%1"_s.arg(pretend.serverPort()).toUtf8());

    QQmlApplicationEngine engine;
    QQuickWindow *window = shown(engine);
    QVERIFY(window);
    QQuickItem *view = settingsOn(engine, window, u"general"_s);
    QVERIFY(view);
    QQmlComponent component(&engine);
    component.setData("import QtQuick\nTextInput { objectName: \"typed\"; text: \"abc\";"
                      " width: 200; height: 30; z: 1000; activeFocusOnTab: true }\n",
                      QUrl());
    std::unique_ptr<QQuickItem> field(qobject_cast<QQuickItem *>(component.create()));
    QVERIFY2(field, qPrintable(component.errorString()));
    field->setParentItem(window->contentItem());
    field->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(field->hasActiveFocus());
    field->setProperty("cursorPosition", 3);
    QTest::keyClick(window, Qt::Key_Right);
    QVERIFY(field->hasActiveFocus());
    field->setProperty("cursorPosition", 0);
    QTest::keyClick(window, Qt::Key_Left);
    QVERIFY(field->hasActiveFocus());
    QCOMPARE(window->findChild<QQuickItem *>(u"settings-view"_s), view);
}
