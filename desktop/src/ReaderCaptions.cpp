#include "ReaderCaptions.h"

#include "KeyShapes.h"
#include "Words.h"

#include <QVariantMap>

#include <optional>
#include <utility>

using Qt::Literals::StringLiterals::operator""_s;

ReaderCaptions::ReaderCaptions(QObject *parent)
    : ReaderCardCaptions(parent)
{
}

QString ReaderCardCaptions::volumePanel() const
{
    return Words::readerVolumePanel();
}

QString ReaderCaptions::settings() const
{
    return Words::readerSettings();
}

QString ReaderCaptions::fullScreen() const
{
    return Words::readerFullScreen(true);
}

QString ReaderCaptions::leaveFullScreen() const
{
    return Words::readerFullScreen(false);
}

QString ReaderCaptions::nextPage() const
{
    return Words::readerPage(true);
}

QString ReaderCaptions::previousPage() const
{
    return Words::readerPage(false);
}

QString ReaderCaptions::nextChapter() const
{
    return Words::readerChapterStep(true);
}

QString ReaderCaptions::previousChapter() const
{
    return Words::readerChapterStep(false);
}

QString ReaderCardCaptions::cardTitle() const
{
    return Words::readerCardTitle();
}

QString ReaderCardCaptions::closeCard() const
{
    return Words::readerCloseCard();
}

QString ReaderCardCaptions::backToSeries() const
{
    return Words::readerBackToSeries();
}

QString ReaderCardCaptions::stayHere() const
{
    return Words::readerStayHere();
}

QString ReaderCardCaptions::thisSeries() const
{
    return Words::readerThisSeries();
}

QString ReaderCardCaptions::thisDesk() const
{
    return Words::readerThisDesk();
}

QString ReaderCardCaptions::deskNote() const
{
    return Words::readerDeskNote();
}

QString ReaderPanelCaptions::pagesGroup() const
{
    return Words::readerDeskGroup(Words::ReaderDeskGroup::Pages);
}

QString ReaderPanelCaptions::comfortGroup() const
{
    return Words::readerDeskGroup(Words::ReaderDeskGroup::Comfort);
}

QString ReaderPanelCaptions::layoutName() const
{
    return Words::readerSetting(Words::ReaderSetting::Layout);
}

QString ReaderPanelCaptions::fitName() const
{
    return Words::readerSetting(Words::ReaderSetting::Fit);
}

QString ReaderPanelCaptions::backdropName() const
{
    return Words::readerSetting(Words::ReaderSetting::Backdrop);
}

QString ReaderPanelCaptions::motionName() const
{
    return Words::readerSetting(Words::ReaderSetting::Motion);
}

QString ReaderCardCaptions::factSeries() const
{
    return Words::readerFact(Words::ReaderFact::Series);
}

QString ReaderCardCaptions::factPages() const
{
    return Words::readerFact(Words::ReaderFact::Pages);
}

QString ReaderCardCaptions::factChapters() const
{
    return Words::readerFact(Words::ReaderFact::Chapters);
}

QString ReaderCardCaptions::factPublished() const
{
    return Words::readerFact(Words::ReaderFact::Published);
}

QString ReaderCardCaptions::factIsbn() const
{
    return Words::readerFact(Words::ReaderFact::Isbn);
}

QString ReaderCardCaptions::factRead() const
{
    return Words::readerFact(Words::ReaderFact::Read);
}

QString ReaderCardCaptions::copyIsbn() const
{
    return Words::readerCopyIsbn();
}

QString ReaderCardCaptions::volumeHead(const QString &entry, const QString &title) const
{
    return Words::readerVolumeHead(entry, title);
}

QString ReaderCardCaptions::published(const QString &iso) const
{
    return Words::readerPublished(iso);
}

QString ReaderCardCaptions::readAt(int page, int count, bool finished, bool webtoon) const
{
    return Words::readerReadAt(page, count, finished, webtoon);
}

QString ReaderCardCaptions::chapterPage(int startPage) const
{
    return Words::readerChapterPage(startPage + 1);
}

QVariantList ReaderPanelCaptions::directions() const
{
    using enum Api::ReadingDirection;
    QVariantList all{QVariantMap{{u"value"_s, -1},
                                 {u"label"_s, Words::readerDirection(std::nullopt)}}};
    for (const auto way : {LeftToRight, RightToLeft, Vertical})
        all.append(QVariantMap{{u"value"_s, std::to_underlying(way)},
                               {u"label"_s, Words::readerDirection(way)}});
    return all;
}

QVariantList ReaderPanelCaptions::layouts() const
{
    using enum Preferences::PageLayout;
    const auto one = [](Preferences::PageLayout which, const QString &name) {
        return QVariantMap{{u"value"_s, std::to_underlying(which)},
                           {u"label"_s, Words::readerLayout(which)},
                           {u"name"_s, name}};
    };
    return {one(Single, u"single"_s), one(Double, u"double"_s), one(Auto, u"auto"_s)};
}

namespace {
QVariantMap aFit(Preferences::Fit which, const QString &name)
{
    return {{u"value"_s, std::to_underlying(which)},
            {u"label"_s, Words::readerFit(which)},
            {u"name"_s, name}};
}
} // namespace

QVariantList ReaderPanelCaptions::fits() const
{
    using enum Preferences::Fit;
    return {aFit(Height, u"height"_s), aFit(Width, u"width"_s), aFit(Original, u"original"_s)};
}

QString ReaderCardCaptions::closeNextOffer() const
{
    return Words::closeNextOffer();
}

QString ReaderPanelCaptions::loupe() const
{
    return Words::readerLoupe();
}

QString ReaderPanelCaptions::scrollingGroup() const
{
    return Words::readerDeskGroup(Words::ReaderDeskGroup::Scrolling);
}

QString ReaderPanelCaptions::controlsGroup() const
{
    return Words::readerDeskGroup(Words::ReaderDeskGroup::Controls);
}

QString ReaderPanelCaptions::sensitivityName() const
{
    return Words::readerSetting(Words::ReaderSetting::Sensitivity);
}

QString ReaderPanelCaptions::autoSpeedName() const
{
    return Words::readerSetting(Words::ReaderSetting::AutoSpeed);
}

QString ReaderPanelCaptions::controlsName() const
{
    return Words::readerSetting(Words::ReaderSetting::Controls);
}

QStringList ReaderPanelCaptions::sensitivityEnds() const
{
    return {Words::readerStepEnd(Words::StepEnd::Gentle),
            Words::readerStepEnd(Words::StepEnd::Lively)};
}

QStringList ReaderPanelCaptions::autoSpeedEnds() const
{
    return {Words::readerStepEnd(Words::StepEnd::Slow), Words::readerStepEnd(Words::StepEnd::Fast)};
}

QVariantList ReaderPanelCaptions::stripControls() const
{
    using Controls = Preferences::StripControls;
    const auto one = [](Controls which, const QString &name) {
        return QVariantMap{{u"value"_s, std::to_underlying(which)},
                           {u"label"_s, Words::readerStripControls(which)},
                           {u"name"_s, name}};
    };
    return {one(Controls::Discreet, u"discreet"_s), one(Controls::OnTheWayUp, u"up"_s),
            one(Controls::OnClick, u"click"_s)};
}

QString ReaderPanelCaptions::atRest() const
{
    return Words::readerStripAtRest();
}

QString ReaderPanelCaptions::stripDeskNote() const
{
    return Words::readerStripDeskNote();
}

QString ReaderPanelCaptions::controlsHint(int which) const
{
    return Words::readerStripControlsHint(Preferences::StripControls(which));
}

QString ReaderPanelCaptions::zoomIn() const
{
    return Words::readerZoomStep(true);
}

QString ReaderPanelCaptions::zoomOut() const
{
    return Words::readerZoomStep(false);
}

QString ReaderCardCaptions::among(int count) const
{
    return Words::readerAmong(count);
}

QString ReaderPanelCaptions::autoRead(bool running) const
{
    return Words::readerAutoRead(running);
}

QVariantList ReaderPanelCaptions::backdrops() const
{
    using Backdrop = Preferences::Backdrop;
    const auto one = [](Backdrop which, const QString &name) {
        return QVariantMap{{u"value"_s, std::to_underlying(which)},
                           {u"label"_s, Words::readerBackdrop(which)},
                           {u"name"_s, name}};
    };
    return {one(Backdrop::Black, u"black"_s), one(Backdrop::Grey, u"grey"_s),
            one(Backdrop::White, u"white"_s)};
}

QVariantList ReaderPanelCaptions::motions() const
{
    using Motion = Preferences::Motion;
    const auto one = [](Motion which, const QString &name) {
        return QVariantMap{{u"value"_s, std::to_underlying(which)},
                           {u"label"_s, Words::readerMotion(which)},
                           {u"name"_s, name}};
    };
    return {one(Motion::Slide, u"slide"_s), one(Motion::Fade, u"fade"_s),
            one(Motion::Instant, u"instant"_s)};
}

QString ReaderPanelCaptions::declares(int declaredDirection) const
{
    const bool known = declaredDirection >= 0
                       && declaredDirection <= std::to_underlying(Api::ReadingDirection::Vertical);
    return Words::readerDeclares(
        known ? std::optional(Api::ReadingDirection(declaredDirection)) : std::nullopt);
}

QString ReaderCaptions::where(const QString &entry, const QString &chapter,
                              const QString &title) const
{
    return Words::readerWhere(entry, chapter, title);
}

QString ReaderCaptions::scrubbing(const QString &chapter, const QString &title, int page) const
{
    return Words::readerScrubbing(chapter, title, page + 1);
}

QString ReaderCaptions::besideLabel(const QString &label, const QString &title) const
{
    return Words::readerBesideLabel(label, title);
}

QString ReaderCardCaptions::volumeEnd(const QString &label, const QString &title, int noun) const
{
    return Words::readerVolumeEnd(label, title, Words::Noun(noun));
}

QString ReaderCardCaptions::volumePanelOf(int noun) const
{
    return Words::readerVolumePanel(Words::Noun(noun));
}

QString ReaderCardCaptions::outOf(int count) const
{
    return Words::readerOutOf(count);
}

QString ReaderPanelCaptions::zoom(qreal level) const
{
    return Words::readerZoom(level);
}

QString ReaderCaptions::shortcuts() const
{
    return Words::readerShortcuts();
}

namespace {

using KeyShapes::gesture;
using KeyShapes::hint;
using KeyShapes::key;
using KeyShapes::sign;

QVariantMap row(Words::ShortcutDoes does, const QVariantList &keys)
{
    return {{u"does"_s, Words::shortcutDoes(does)}, {u"keys"_s, keys}};
}

QVariantMap group(const QString &name, Words::ShortcutGroup which, const QVariantList &rows)
{
    return {{u"name"_s, name}, {u"title"_s, Words::shortcutGroup(which)}, {u"rows"_s, rows}};
}

} // namespace

QVariantList ReaderCaptions::shortcutGroups(bool rightToLeft, bool webtoon, int noun) const
{
    using enum Words::KeyName;
    using enum Words::ShortcutDoes;
    const QString left = u"tabler-arrow-left"_s;
    const QString right = u"tabler-arrow-right"_s;
    const QVariantMap plus = sign(Words::shortcutAnd());
    const QVariantMap either = sign(Words::shortcutOr());

    // A webtoon is one strip: the arrows and the space bar scroll it, Home and End go to its
    // ends, and the A reads it by itself. The card for a book said « Page précédente, suivante »
    // over the left and right arrows, which a strip does not answer to.
    // Chosen before the list, not inside it: a conditional in a branch of another is read twice.
    const Words::ShortcutDoes turnByArrow = rightToLeft ? TurnByArrowRightToLeft : TurnByArrow;
    const Words::ShortcutDoes toTheEnds = rightToLeft ? ToTheEndsRightToLeft : ToTheEnds;
    const QVariantList navigate =
        webtoon
            ? QVariantList{row(ScrollByArrow,
                               {key(u"tabler-arrow-up"_s), key(u"tabler-arrow-down"_s)}),
                           row(ScrollBySpace, {key(Space), sign(Words::shortcutSlash()),
                                               key(Shift), plus, key(Space)}),
                           row(ToTheEndsOfChapter, {key(Home), key(End)}),
                           row(AutoRead, {key(A)})}
            : QVariantList{
                  row(turnByArrow, {key(left), key(right)}),
                  row(TurnBySpace, {key(Space), sign(Words::shortcutSlash()),
                                    key(Shift), plus, key(Space)}),
                  row(toTheEnds, {key(Ctrl), plus, key(left), key(right)}),
                  row(BackAPage, {key(u"tabler-backspace"_s, true)})};

    return {
        group(u"navigate"_s, Words::ShortcutGroup::Navigate, navigate),
        group(u"display"_s, Words::ShortcutGroup::Display,
              {row(FullScreen, {key(F), either, key(F11)}),
               [&] {
                   // Said of what is being read: « Les infos du chapitre » over a chapter.
                   return QVariantMap{{u"does"_s, Words::shortcutDoes(VolumeInfo, Words::Noun(noun))},
                                      {u"keys"_s, QVariantList{key(I)}}};
               }(),
               row(ReaderSettings, {key(S)}),
               row(TheseShortcuts, {key(Question), either, key(F1)})}),
        group(u"zoom"_s, Words::ShortcutGroup::Zoom,
              {row(ZoomByKey, {key(Ctrl), plus, key(u"tabler-plus"_s),
                               key(u"tabler-minus"_s)}),
               row(BackToWhole, {key(Ctrl), plus, key(Zero)}),
               row(ZoomByWheel, {key(Ctrl), plus, gesture(u"tabler-mouse"_s)}),
               row(ZoomWhereAimed, {gesture(u"tabler-mouse"_s), hint(Words::doubleClick())}),
               row(Pinch, {gesture(u"tabler-hand-two-fingers"_s)})}),
        group(u"leave"_s, Words::ShortcutGroup::Leave,
              {row(CloseWhatIsOpen, {key(Escape)}),
               row(BackToSeries, {key(Alt), plus, key(left)}),
               row(CloseReader, {key(Ctrl), plus, key(W)})}),
    };
}
