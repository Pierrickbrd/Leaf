#pragma once

// Folders of bare scans on the disk, for the tests that walk a drop.
//
// `holds_the_imports` and `holds_the_review` each carried the same two helpers; one of them had
// grown a parameter the other lacked, the way a copy drifts.

#include "Zip.h"

#include <QDir>
#include <QFile>
#include <QString>
#include <QtTest>

using namespace Qt::StringLiterals;

namespace Folders {

/// Volumes `from` to `to` in `folder`, real archives that say nothing about themselves: what a
/// folder of bare scans holds, so every role around them is read from the shape of the folders.
/// Says whether they were written: a `QVERIFY` in here only leaves this function, and the test
/// went on over a folder that was never made. Write `QVERIFY(Folders::bareVolumes(...))`.
[[nodiscard]] inline bool bareVolumes(const QString &folder, int from, int to)
{
    if (!QDir().mkpath(folder)) {
        QTest::qFail("bareVolumes: the folder could not be made", __FILE__, __LINE__);
        return false;
    }
    for (int number = from; number <= to; ++number) {
        QFile file(folder + u"/Tome %1.cbz"_s.arg(number));
        if (!file.open(QIODevice::WriteOnly)) {
            QTest::qFail("bareVolumes: a volume could not be written", __FILE__, __LINE__);
            return false;
        }
        file.write(Zip::volume({}));
    }
    return true;
}

/// A shelf with nothing said anywhere, under `root/BD`: a universe of two series, one series in
/// two editions of `perEdition` volumes each, and a folder of scans with no title — the three
/// things a shape is read as, side by side. Returns the shelf's path, or nothing when a folder
/// could not be written (the failure is already said).
inline QString aShelfOfUnsaidFolders(const QString &root, int perEdition = 3)
{
    const QString bd = QDir(root).filePath(u"BD"_s);
    if (!bareVolumes(bd + u"/Terres d'Arran/Elfes"_s, 1, 4)
        || !bareVolumes(bd + u"/Terres d'Arran/Mages"_s, 1, 3)
        || !bareVolumes(bd + u"/Dragon Ball/Perfect"_s, 1, perEdition)
        || !bareVolumes(bd + u"/Dragon Ball/Original"_s, 1, perEdition)
        || !bareVolumes(bd + u"/Vrac"_s, 1, 2))
        return {};
    return bd;
}

} // namespace Folders
