#pragma once

// The two palettes, and which one is on.
//
// The values below are the ones whose contrast was measured — #E9E3D6 for paper, #0A6A55 for
// accent. A close cousin of each circulates elsewhere as prose, #EDE7DA and #0B6B4F, close
// enough to pass at a glance and never measured. Recopying that pair over the measured ones
// is a regression that compiles.
//
// The cover shadow is painted by CoverShadow.qml from a nine-slice texture: every delegate
// shares two small decoded images instead of running a blur while the grid scrolls. Its values
// are the measured card elevation —
//   card: 0 1px 2px rgb(26 29 27 / .07), 0 8px 24px -6px rgb(26 29 27 / .14)
//         dark: 0 1px 2px rgb(0 0 0 / .55), 0 10px 28px -8px rgb(0 0 0 / .65)
// The bar's smaller shadow belongs to the bar itself, which is not drawn yet:
//   bar:  0 1px 1px rgb(26 29 27 / .05)   dark: 0 1px 1px rgb(0 0 0 / .4)
// Qt 6.4.2 has no MultiEffect, and a blur recomputed by every delegate of a scrolling grid is
// the cost the texture exists to avoid — two decoded images shared by all of them instead.
// (This used to add that CI had no Qt5Compat GraphicalEffects module at all. It has, since
// `qml6-module-qt5compat-graphicaleffects` joined the workflow's apt line, and the QML has
// been importing it for a while; the reason above is the one that still holds.) Elevation and
// tone stay coupled: a card carries a shadow, therefore its tone gap can stay small.

#include "Fonts.h"

#include <QColor>
#include <QHash>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QStringList>
#include <QWindow>

/// The colour tokens, in the theme that is on and the palette it wears.
///
/// A layer of `Theme` and not a class of its own for QML: one object answers to `Theme`, and
/// every token is read as `Theme.paper`. They are split off because twenty-two tokens, each a
/// property and a getter, were more than half of what `Theme` held — Sonar's `cpp:S1448`, a
/// class with forty methods — while sharing with the rest of it nothing but which theme is on.
/// What stays in `Theme` is the choosing: dark or light, which palette, the profile tints, the
/// radii and the families.
class ThemeColours : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QColor paper READ paper NOTIFY changed)
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)
    Q_PROPERTY(QColor onBar READ onBar NOTIFY changed)
    Q_PROPERTY(QColor onPaper READ onPaper NOTIFY changed)
    Q_PROPERTY(QColor rule READ rule NOTIFY changed)
    Q_PROPERTY(QColor ink READ ink NOTIFY changed)
    Q_PROPERTY(QColor inkSoft READ inkSoft NOTIFY changed)
    Q_PROPERTY(QColor inkFaint READ inkFaint NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor accentWash READ accentWash NOTIFY changed)
    /// What is written on an accent pill — the resume band's button. Accent is dark in
    /// the light theme and bright in the dark one, so its label turns over with it; a
    /// single fixed tone is unreadable on one of the two.
    Q_PROPERTY(QColor onAccent READ onAccent NOTIFY changed)
    /// The deeper accent under a key of the reader's shortcuts card: the lip that makes a
    /// flat pill read as a key that can be pressed. Darker than `accent` in both themes.
    Q_PROPERTY(QColor accentLip READ accentLip NOTIFY changed)
    /// The key that carries a volume's ISBN as a barcode: its face, its bars and words, its
    /// lip. Not `accent` and `onAccent`, which turn over with the theme — in the light one
    /// they drew light bars on a dark ground, a code a scanner reads inverted or not at all
    /// (ruling of 22/10/2026). Dark bars on a light accent in both themes; the dark values are
    /// the approved key's, the light ones a paler accent.
    /// How far through, along the foot of a cover: the vivid accent in both themes. The light
    /// theme's own accent sank into the veil every cover now has (ruling of 24/11/2026), and
    /// what lies under it is an illustration, which has no theme.
    Q_PROPERTY(QColor coverAccent READ coverAccent NOTIFY changed)
    Q_PROPERTY(QColor barcodeFace READ barcodeFace NOTIFY changed)
    Q_PROPERTY(QColor barcodeInk READ barcodeInk NOTIFY changed)
    Q_PROPERTY(QColor barcodeLip READ barcodeLip NOTIFY changed)
    Q_PROPERTY(QColor alert READ alert NOTIFY changed)
    Q_PROPERTY(QColor alertWash READ alertWash NOTIFY changed)
    /// The reader has paper of its own, deeper than the application's: a white page needs
    /// 1.50:1 behind it to keep an edge, and an application background cannot go that dark.
    /// No longer behind the pages, which take `readerBlack` and its two siblings: what is left
    /// of it is the veil of the reader's shortcuts card, which belongs to the theme.
    Q_PROPERTY(QColor readerPaper READ readerPaper NOTIFY changed)
    /// The three backdrops a reader may put behind the pages (`Preferences.backdrop`,
    /// choice of 22/10/2026). They are chosen for the pages and not for the application: black
    /// is black and white is white whichever theme is on, so `readerPaper` — cream in the light
    /// theme — is not one of them. A grey with the palette's lean to green, so it reads as
    /// Leaf's and not as a window manager's; and a paper white rather than #FFFFFF, which
    /// beside a scanned page — never pure white — makes the page look dirty. The two themes
    /// differ by a hair only because every token must (`keeps_its_contrast`).
    Q_PROPERTY(QColor readerBlack READ readerBlack NOTIFY changed)
    Q_PROPERTY(QColor readerGrey READ readerGrey NOTIFY changed)
    Q_PROPERTY(QColor readerWhite READ readerWhite NOTIFY changed)

public:
    using QObject::QObject;

    bool dark() const { return m_dark; }

protected:
    /// The two writes a layer above makes: the mode, and the palette read for it.
    void turn(bool dark) { m_dark = dark; }
    void paint(const QHash<QString, QRgb> &light, const QHash<QString, QRgb> &night)
    {
        m_light = light;
        m_night = night;
    }

public:

    QColor paper() const;
    QColor surface() const;
    QColor onBar() const;
    QColor onPaper() const;
    QColor rule() const;
    QColor ink() const;
    QColor inkSoft() const;
    QColor inkFaint() const;
    QColor accent() const;
    QColor accentWash() const;
    QColor onAccent() const;
    QColor accentLip() const;
    QColor coverAccent() const;
    QColor barcodeFace() const;
    QColor barcodeInk() const;
    QColor barcodeLip() const;
    QColor alert() const;
    QColor alertWash() const;
    QColor readerPaper() const;
    QColor readerBlack() const;
    QColor readerGrey() const;
    QColor readerWhite() const;

signals:
    /// Anything a binding on a token, or on the choice that moves one, should be re-read for.
    void changed();

private:
    bool m_dark = false;
    QHash<QString, QRgb> m_light;
    QHash<QString, QRgb> m_night;
    /// The palette's value for `token` when it has one, else the commune's own.
    QColor tinted(const char *token, QRgb light, QRgb night) const;
};

class Theme : public ThemeColours
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY changed)

    Q_PROPERTY(int cardRadius READ cardRadius CONSTANT)
    Q_PROPERTY(int coverRadius READ coverRadius CONSTANT)
    Q_PROPERTY(int buttonRadius READ buttonRadius CONSTANT)
    /// How far the focus ring stands off the cover. Wider in the dark, because a light gap
    /// reads wider than a dark one of the same size.
    Q_PROPERTY(int focusGap READ focusGap NOTIFY changed)

    /// The two families, reached from QML through Theme rather than a second singleton:
    /// `Fonts` is a C++ namespace, not a QML type, and a family is a token like a colour —
    /// it describes how the interface is painted.
    /// The sixteen colours a profile can wear, by the id the server stores — no accent, palette
    /// order. A swatch picker iterates this and reads `profileTints` for each.
    Q_PROPERTY(QStringList profileColors READ profileColors CONSTANT)
    Q_PROPERTY(QVariantMap profileTints READ profileTints NOTIFY changed)
    Q_PROPERTY(QColor profileInk READ profileInk NOTIFY changed)

    /// The palette the personal library wears, by id (`desktop/data/palettes.json`), or empty
    /// for the commune\'s own green. Every colour token below follows it, in both themes, so a
    /// screen that uses tokens changes colour without knowing a palette exists.
    Q_PROPERTY(QString palette READ palette WRITE setPalette NOTIFY changed)

    /// The palettes a personal library may wear, in file order: `{ id, name, accent }`, the
    /// accent in the current theme. What the colour picker draws; the choice is the id.
    Q_PROPERTY(QVariantList palettes READ palettes NOTIFY changed)

    Q_PROPERTY(QString displayFamily READ displayFamily CONSTANT)
    Q_PROPERTY(QString textFamily READ textFamily CONSTANT)
    /// The system's fixed-width family, for a command to be typed as shown: set like a
    /// terminal, every space and hyphen of it is one character wide and none can be misread.
    Q_PROPERTY(QString commandFamily READ commandFamily CONSTANT)

public:
    using ThemeColours::ThemeColours;

    QVariantList palettes() const;
    QString palette() const { return m_palette; }
    void setPalette(const QString &id);

    void setDark(bool dark);

    /// Qt 6.4 has no QStyleHints::colorScheme — it arrived in 6.5 — so the desktop's own
    /// window colour is what there is to read.
    Q_INVOKABLE void followSystem();
    /// What the reader asked for, when they asked for something. `System` hands the choice
    /// back to the desktop, which is what `followSystem` reads.
    Q_INVOKABLE void follow(int appearance);

    /// One pixel of the window, in layout units: what a line must measure to be one pixel
    /// wide and not a pixel and a bit. Asked of the window and not of `Screen`, because the
    /// two disagree — 2 for the screen against 1.33 for the window that is on it, in the
    /// harness the shelf tests run in — and it is the window that draws.
    ///
    /// A `QVariant` and not a `const QWindow *`: QML only converts to a pointer type that
    /// `QMetaType` knows derives from `QObject`, and it does not for a pointer to const. Read
    /// here as the window it is, or as none.
    Q_INVOKABLE qreal hairOf(const QVariant &window) const;

    /// Each profile colour in the current theme, by id, and what is written on them. Properties
    /// that notify, like every other token: a swatch bound to them turns with the theme without
    /// the screen having to know that it should.
    QVariantMap profileTints() const;
    QColor profileInk() const;
    /// One tint out of `profileTints`, with the neutral for an id this client was not taught —
    /// the server may learn a colour before the client does. The map is an argument and not
    /// read in here so that a binding calling this one depends on it and re-evaluates; a
    /// lookup inside would be invisible to the binding and stay stale after a theme change.
    Q_INVOKABLE QColor profileTintIn(const QVariantMap &tints, const QString &color) const;
    QStringList profileColors() const;

    int cardRadius() const { return 18; }
    int coverRadius() const { return 12; }
    int buttonRadius() const { return 12; }
    int focusGap() const { return dark() ? 3 : 2; }

    QString displayFamily() const { return Fonts::display(); }
    QString textFamily() const { return Fonts::text(); }
    QString commandFamily() const;

private:
    QString m_palette;
};
