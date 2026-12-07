#pragma once

// Waiting for a condition, and failing when it never comes.
//
// Eight test files each wrote `for (i < 200 && loading()) qWait(10)`: a loop that leaves
// without a word when the time is up, so a client that never finished loading was read at
// the moment the loop gave up and failed on whatever assertion came next — an error about
// a list, for a bug in a request. These say what was awaited, leave as soon as it is true
// instead of after a fixed pause, and answer whether it came: `QVERIFY` and `QTRY_VERIFY`
// in a helper only leave the helper, so the caller went on over a list that never loaded and
// dereferenced nothing. Write `QVERIFY(settleUntil(...))`.

#include <QtTest>

#include <functional>

/// Waits (up to `ms`) until `until()` holds; a failure names the wait and not its after-effect.
[[nodiscard]] inline bool settleUntil(const std::function<bool()> &until, int ms = 5000)
{
    if (QTest::qWaitFor(until, ms))
        return true;
    QTest::qFail("settleUntil: the awaited condition never held", __FILE__, __LINE__);
    return false;
}

/// Waits (up to `ms`) for an object that says `loading()` to stop saying it.
template <typename Loading>
[[nodiscard]] bool settleWhileLoading(const Loading *what, int ms = 5000)
{
    if (QTest::qWaitFor([what] { return !what->loading(); }, ms))
        return true;
    QTest::qFail("settleWhileLoading: it was still loading", __FILE__, __LINE__);
    return false;
}
