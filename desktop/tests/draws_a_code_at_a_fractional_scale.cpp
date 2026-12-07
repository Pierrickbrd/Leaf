// A QR code drawn at a scale of 1,3333, the one the desktop of the person who found the
// fault was set to. A module of four item pixels is 5,33 on the screen, so the columns came
// out alternately 5 and 6 pixels wide, and some phones missed them. `keeps_the_bond` draws at
// a scale of one, where the two ways of counting are the same number; this is the case where
// they are not, which is why it is a program of its own: the scale is read once, when the
// application is created, and every other test of the client runs at one.
#include "QrImage.h"

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QQuickWindow>
#include <QTest>

using namespace Qt::StringLiterals;

class DrawsACodeAtAFractionalScale : public QObject
{
    Q_OBJECT

private slots:
    void every_module_is_the_same_whole_number_of_screen_pixels_wide()
    {
        QQuickWindow window;
        const qreal ratio = window.effectiveDevicePixelRatio();
        QVERIFY2(ratio > 1.3 && ratio < 1.4, qPrintable(u"ratio %1"_s.arg(ratio)));

        const QString link = u"leaf://leaf.example.net/lier/M4TZ-7BXC"_s;
        const QrImage::Modules modules = QrImage::modules(link);
        const int across = modules.size + 2 * QrImage::QuietZone;
        // Four item pixels a module: 5,33 on the screen.
        const qreal itemSide = across * 4;
        QrCode item;
        item.setParentItem(window.contentItem());
        item.setText(link);
        item.setSize(QSizeF(itemSide, itemSide));
        QCOMPARE(item.window(), &window);

        const int side = int(itemSide * ratio);
        QImage picture(side, side, QImage::Format_RGB32);
        picture.fill(Qt::magenta);
        QPainter painter(&picture);
        painter.scale(ratio, ratio);
        item.paint(&painter);
        painter.end();

        // The top row of a finder pattern is seven dark modules in a row, and the first dark
        // pixel after the quiet zone starts it: its run is seven whole modules, and a module is
        // a whole number of screen pixels.
        const int pixels = side / across;
        const int row = (QrImage::QuietZone * pixels + pixels / 2) + (side - across * pixels) / 2;
        int first = -1;
        int run = 0;
        for (int x = 0; x < side; ++x) {
            const bool dark = qGray(picture.pixel(x, row)) < 128;
            if (dark && first < 0)
                first = x;
            if (dark && first >= 0 && run == x - first)
                ++run;
        }
        QVERIFY(first > 0);
        QCOMPARE(run, 7 * pixels);
    }
};

int main(int argc, char *argv[])
{
    qputenv("QT_SCALE_FACTOR", "1.3333");
    QGuiApplication app(argc, argv);
    DrawsACodeAtAFractionalScale tc;
    QTest::setMainSourcePath(__FILE__);
    return QTest::qExec(&tc, argc, argv);
}

#include "draws_a_code_at_a_fractional_scale.moc"
