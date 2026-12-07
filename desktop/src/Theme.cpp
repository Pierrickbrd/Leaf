#include "Theme.h"

#include <QFile>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QGuiApplication>
#include <QStyleHints>
#include <QPalette>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace {
/// One token, both themes. Paired here rather than in two tables, so a value added to one
/// and forgotten in the other cannot compile.
///
/// The values are QRgb and not strings on purpose. `QString(const char16_t *)` does not
/// exist, and the obvious repair — the single-byte-encoding string view — is refused by
/// `tools/bytes_stay_utf8.py`, which bans that encoding's name anywhere under `desktop/`.
/// Hex integers read exactly like a colour swatch and allocate nothing.
QColor pick(bool dark, QRgb light, QRgb night)
{
    return QColor::fromRgb(dark ? night : light);
}

/// The sixteen profile tints, in palette order. The id is what the server stores, without
/// accent; the two values are the measured ones, light then dark.
struct Tint {
    const char *id;
    QRgb light;
    QRgb night;
};
constexpr std::array<Tint, 16> Tints{{
    {"emeraude", 0x0A6A55u, 0x2FB98Bu}, {"sapin", 0x2E5E2Au, 0x7CC46Fu},
    {"sauge", 0x4A6650u, 0x9DBEA2u},    {"olive", 0x5E6216u, 0xC2C55Au},
    {"ocre", 0x855A0Cu, 0xE5B04Au},     {"ambre", 0x8F4A0Au, 0xF0A050u},
    {"corail", 0xA23B2Au, 0xF2846Eu},   {"framboise", 0xA3264Au, 0xF07A95u},
    {"rose", 0xA33C7Au, 0xEB8CC4u},     {"prune", 0x6E2A63u, 0xD58BCBu},
    {"violet", 0x5B3A8Eu, 0xB49AEEu},   {"indigo", 0x3B4392u, 0x949DF0u},
    {"bleu", 0x1F5590u, 0x6FA8EEu},     {"azur", 0x0C6283u, 0x4FBCE4u},
    {"ardoise", 0x4A5768u, 0xA6B4C6u},  {"terre", 0x6B4E3Au, 0xC9A58Au},
}};
constexpr int Slate = 14;
} // namespace

namespace {
/// The eight palettes, read once from the file the build embeds. A missing or broken file
/// gives none, and every token then keeps the commune's own colour: a personal library with
/// no palette is the commune's look, which is wrong but readable, where a black window is not.
const QJsonArray &loadedPalettes()
{
    static const QJsonArray all = [] {
        QFile file(QStringLiteral(":/leaf/palettes.json"));
        if (!file.open(QIODevice::ReadOnly))
            return QJsonArray{};
        return QJsonDocument::fromJson(file.readAll()).array();
    }();
    return all;
}
} // namespace

void Theme::setPalette(const QString &id)
{
    if (m_palette == id)
        return;
    m_palette = id;
    QHash<QString, QRgb> light;
    QHash<QString, QRgb> night;
    for (const QJsonValue &one : loadedPalettes()) {
        const QJsonObject palette = one.toObject();
        if (palette.value(QStringLiteral("id")).toString() != id)
            continue;
        const auto read = [&palette](const QString &mode) {
            QHash<QString, QRgb> tokens;
            const QJsonObject all = palette.value(mode).toObject();
            for (auto at = all.begin(); at != all.end(); ++at)
                tokens.insert(at.key(), QColor(at.value().toString()).rgb());
            return tokens;
        };
        light = read(u"light"_s);
        night = read(u"dark"_s);
    }
    paint(light, night);
    emit changed();
}

QVariantList Theme::palettes() const
{
    QVariantList out;
    for (const QJsonValue &one : loadedPalettes()) {
        const QJsonObject palette = one.toObject();
        const QJsonObject mine = palette.value(ThemeColours::dark() ? u"dark"_s : u"light"_s).toObject();
        out.append(QVariantMap{{QStringLiteral("id"), palette.value(u"id"_s).toString()},
                               {QStringLiteral("name"), palette.value(u"name"_s).toString()},
                               {QStringLiteral("accent"), QColor(mine.value(u"accent"_s).toString())}});
    }
    return out;
}

QColor ThemeColours::tinted(const char *token, QRgb light, QRgb night) const
{
    const QHash<QString, QRgb> &mine = m_dark ? m_night : m_light;
    if (const auto found = mine.constFind(QString::fromUtf8(token)); found != mine.constEnd())
        return QColor::fromRgb(*found);
    return QColor::fromRgb(m_dark ? night : light);
}

void Theme::setDark(bool dark)
{
    if (ThemeColours::dark() == dark)
        return;
    turn(dark);
    emit changed();
}

void Theme::follow(int appearance)
{
    // The numbers are `Preferences::Appearance`, passed as an int so that `Theme` — which
    // knows what a palette is and nothing else — does not have to include the object that
    // knows what a reader asked for.
    switch (appearance) {
    case 1:
        setDark(false);
        return;
    case 2:
        setDark(true);
        return;
    default:
        followSystem();
    }
}

qreal Theme::hairOf(const QVariant &window) const
{
    const auto *shown = qobject_cast<const QWindow *>(window.value<QObject *>());
    const qreal ratio = shown ? shown->devicePixelRatio() : 1.0;
    return ratio > 0 ? 1.0 / ratio : 1.0;
}

void Theme::followSystem()
{
    // Lightness, not a colour comparison: a desktop may tint its window colour, and what
    // decides a theme is whether it is dark, not which hue it is dark in.
    //
    // What this depends on, because no test can see it: Qt only puts the desktop's colours
    // in this palette when a platform theme plugin is loaded — `qt6-gtk-platformtheme` on
    // Ubuntu. Without one, Qt answers with its own default, which is light, and the client
    // would come up light on a dark desktop with nothing to say about it. Both tests here
    // set the palette themselves, so neither would notice.
    //
    // Measured on the machine this is built for, 4 September 2026, GNOME set to prefer-dark:
    // the window colour comes back #323232, lightness 50 against the 128 threshold, and the
    // dark theme is chosen. The plugin is installed and this works.
    //
    // Qt 6.5 answers the question directly with QStyleHints::colorScheme, which reads the
    // XDG appearance portal and needs no plugin. When this moves past 6.4, prefer it — that
    // is the fix, not a D-Bus reader written here for a case this machine does not have.
#if defined(Q_OS_WIN) && QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    // Windows says it directly, from the setting of its own personalisation page; Qt 6.5 is
    // the first to hand it over. Unknown is a palette Qt could not read, and falls through
    // to the lightness below like every other platform.
    if (const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
        scheme != Qt::ColorScheme::Unknown) {
        setDark(scheme == Qt::ColorScheme::Dark);
        return;
    }
#endif
    setDark(QGuiApplication::palette().color(QPalette::Window).lightness() < 128);
}

QColor ThemeColours::paper() const        { return tinted("paper", 0xE9E3D6u, 0x0C100Eu); }
QColor ThemeColours::surface() const      { return tinted("surface", 0xF0ECE3u, 0x141916u); }
// The bar sits one step above the paper it lives on: 12 per channel in the light theme, the
// same colour in the dark. It read the `onPaper` token for both, so every palette of the
// picker drew the bar and the paper alike while only the built-in one kept the step.
QColor ThemeColours::onBar() const
{
    const QColor base = onPaper();
    if (m_dark)
        return base;
    const auto up = [](int channel) { return std::min(channel + 12, 255); };
    return QColor(up(base.red()), up(base.green()), up(base.blue()));
}
QColor ThemeColours::onPaper() const      { return tinted("onPaper", 0xDFD6C9u, 0x1B211Du); }
QColor ThemeColours::rule() const         { return tinted("rule", 0xC2BEB5u, 0x2A322Cu); }
QColor ThemeColours::ink() const          { return tinted("ink", 0x1A1D1Bu, 0xE7EBE7u); }
QColor ThemeColours::inkSoft() const      { return tinted("inkSoft", 0x555C56u, 0x99A39Bu); }
QColor ThemeColours::inkFaint() const     { return tinted("inkFaint", 0x666C63u, 0x6B756Du); }
QColor ThemeColours::accent() const      { return tinted("accent", 0x0A6A55u, 0x2FB98Bu); }
QColor ThemeColours::accentWash() const  { return tinted("wash", 0xC9DCD3u, 0x12241Du); }
QColor ThemeColours::onAccent() const    { return tinted("on", 0xF0ECE3u, 0x08110Du); }
// The dark value is the mockup's (#1A7558 under #2FB98B); the light one keeps the same step
// down from its own accent.
QColor ThemeColours::accentLip() const   { return tinted("lip", 0x054537u, 0x1A7558u); }
// The dark values are `accent`, `onAccent` and `accentLip` as approved; the light ones a
// paler accent under a near-black, the lip the same step down. 7,69:1 and 8,54:1.
QColor ThemeColours::coverAccent() const { return tinted("cover", 0x2FB98Bu, 0x2FB98Bu); }
QColor ThemeColours::barcodeFace() const  { return tinted("cover", 0x4CC59Bu, 0x2FB98Bu); }
QColor ThemeColours::barcodeInk() const   { return pick(m_dark, 0x0A1712u, 0x08110Du); }
QColor ThemeColours::barcodeLip() const   { return tinted("lip", 0x2B8F6Cu, 0x1A7558u); }
// Garnet, where this was amber. One alert colour and not two: a red beside an orange would
// be the « one colour per value » the architecture refuses for pills, and what changes here is
// the value, not the role. The eleven places that call these — the badge of a card that
// failed, « Abandonner », the notes of the settings screen, the two breakdown banners, the
// Attention tone of the import tree — do not move a line.
//
// The hollow of a hovered row decided the dark value: a deeper garnet fell to 4,44 there,
// under the floor. `keeps_its_contrast` holds the four figures of each theme.
QColor ThemeColours::alert() const        { return pick(m_dark, 0x8E1F2Bu, 0xE0656Eu); }
QColor ThemeColours::alertWash() const    { return pick(m_dark, 0xF2DCE0u, 0x2A1216u); }
QColor ThemeColours::readerPaper() const  { return pick(m_dark, 0xDCD2BCu, 0x070908u); }
// A hair apart between the themes, only because a token must differ (see the header); the
// dark theme's black is `readerPaper`'s own, the one the reader had before it was a choice.
QColor ThemeColours::readerBlack() const  { return pick(m_dark, 0x0A0C0Bu, 0x070908u); }
QColor ThemeColours::readerGrey() const   { return pick(m_dark, 0x2B2F2Cu, 0x292D2Au); }
QColor ThemeColours::readerWhite() const  { return pick(m_dark, 0xF4F3EFu, 0xF2F1EDu); }

QVariantMap Theme::profileTints() const
{
    QVariantMap tints;
    for (const Tint &tint : Tints)
        tints.insert(QString::fromUtf8(tint.id), pick(ThemeColours::dark(), tint.light, tint.night));
    return tints;
}

QColor Theme::profileTintIn(const QVariantMap &tints, const QString &color) const
{
    if (const QVariant found = tints.value(color); found.isValid())
        return found.value<QColor>();
    return pick(ThemeColours::dark(), Tints[Slate].light, Tints[Slate].night);
}

// The initial is the surface tone of the theme it is in, the same inversion `onAccent`
// makes: pale on the dark tints of the light theme, near-black on the bright ones of the
// dark theme. `keeps_its_contrast` holds all thirty-two pairs at 4,5:1.
QColor Theme::profileInk() const   { return pick(ThemeColours::dark(), 0xF0ECE3u, 0x0C100Eu); }

QStringList Theme::profileColors() const
{
    QStringList ids;
    for (const Tint &tint : Tints)
        ids << QString::fromUtf8(tint.id);
    return ids;
}

QString Theme::commandFamily() const
{
    return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
}
