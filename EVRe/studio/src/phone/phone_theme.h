/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's theme for QML (PhoneTheme, a singleton): the colours of Theme::colorsFor, the desktop's table, `dark`, the
 * look shown now, and `choice`, what Settings holds: "system" follows the phone's day and night while the app runs,
 * "light" and "dark" stay. A look chosen is saved in "ui/dark" as the desktop saves it; System is that key not there, so
 * a new install follows the phone and a look chosen before is kept. Main.qml colours Material from it (theme, accent, background),
 * and every screen takes its colours from here, so both looks keep the desktop's contrast (theme.h).
 * The soft tones (accentSoft, goodSoft, warnSoft, badSoft) are the phone's own, made here from the table and nowhere
 * else: a state's colour laid over the surface at a small share, behind a chip, the link's pill, the chosen tab and the
 * write sheet's question. They are mixed, not see-through, so a text on them keeps a known contrast (the state's
 * colour, or the text colour, on them stays at 4.5:1 or more in both looks); the desktop has no such tone.
 * unitTones: a colour per kind of unit (unitFamily), for the small lines of the last values: volts one, amperes another,
 * so a list of rows is told apart at a glance. Not the chart's colours (series): those say which line of the chart a register is, on the bar at its row's start.
 * Told apart by colour-blind eyes too, in this order, 3:1 or more to the surface in both looks; no red, which means an error here.
 * monoFamily: a fixed-pitch family the font database has (the Monitor's bytes in columns). Android's "monospace" is an
 * alias of its fonts.xml that Qt does not read: asked by that name, a Samsung phone drew Roboto, its "1"s narrow and
 * the bytes out of line. So the files' own names first (Droid Sans Mono, Cutive Mono, ...), then the platform's fixed
 * font (QFontDatabase::FixedFont). */
#pragma once

#include <QColor>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "ui/theme.h"

class PhoneTheme : public QObject {
	Q_OBJECT
	QML_ELEMENT
	QML_SINGLETON
	Q_PROPERTY(bool dark READ dark NOTIFY changed)
	Q_PROPERTY(QString choice READ choice WRITE setChoice NOTIFY choiceChanged)
	Q_PROPERTY(QColor bg READ bg NOTIFY changed)
	Q_PROPERTY(QColor surface READ surface NOTIFY changed)
	Q_PROPERTY(QColor surface2 READ surface2 NOTIFY changed)
	Q_PROPERTY(QColor border READ border NOTIFY changed)
	Q_PROPERTY(QColor text READ text NOTIFY changed)
	Q_PROPERTY(QColor muted READ muted NOTIFY changed)
	Q_PROPERTY(QColor accent READ accent NOTIFY changed)
	Q_PROPERTY(QColor accentFill READ accentFill NOTIFY changed)
	Q_PROPERTY(QColor badFill READ badFill NOTIFY changed)
	Q_PROPERTY(QColor accentSoft READ accentSoft NOTIFY changed)
	Q_PROPERTY(QColor goodSoft READ goodSoft NOTIFY changed)
	Q_PROPERTY(QColor warnSoft READ warnSoft NOTIFY changed)
	Q_PROPERTY(QColor badSoft READ badSoft NOTIFY changed)
	Q_PROPERTY(QColor control READ control NOTIFY changed)
	Q_PROPERTY(QColor good READ good NOTIFY changed)
	Q_PROPERTY(QColor warn READ warn NOTIFY changed)
	Q_PROPERTY(QColor bad READ bad NOTIFY changed)
	Q_PROPERTY(QColor grid READ grid NOTIFY changed)
	Q_PROPERTY(QVariantList series READ series NOTIFY changed)
	Q_PROPERTY(QVariantList unitTones READ unitTones NOTIFY changed)
	Q_PROPERTY(QString monoFamily READ monoFamily CONSTANT)

public:
	explicit PhoneTheme(QObject *parent = nullptr);

	/* a text whose long names and paths may wrap after a "_", "/" or "\" (an invisible break there): without one a name longer than the
	 * line broke through a word. An Arabic sentence that begins with a register's name or another Latin word gets a mark
	 * that it reads from the right (a QML Text goes by its first letter: "FAN_SPEED: ..." ran from the left, its words in
	 * the wrong order; the desktop's widgets take the window's direction) */
	Q_INVOKABLE static QString breakable(const QString &text);

	bool dark() const { return dark_; }
	QString choice() const { return choice_; }
	void setChoice(const QString &choice); /* "system", "light" or "dark", saved at once */
	void setDark(bool dark) { setChoice(dark ? QStringLiteral("dark") : QStringLiteral("light")); }
	/* the phone turned to its day or its night: shown when the choice is System */
	void followSystem();
	/* tests: the phone's own look, in place of this PC's (then followSystem()) */
	static void setSystemDarkForTests(bool dark);
	QColor bg() const { return colors_.bg; }
	QColor surface() const { return colors_.surface; }
	QColor surface2() const { return colors_.surface2; }
	QColor border() const { return colors_.border; }
	QColor text() const { return colors_.text; }
	QColor muted() const { return colors_.muted; }
	QColor accent() const { return colors_.accent; }
	QColor accentFill() const { return colors_.accentFill; }
	QColor badFill() const { return colors_.badFill; }
	QColor accentSoft() const { return soft(colors_.accent); }
	QColor goodSoft() const { return soft(colors_.good); }
	QColor warnSoft() const { return soft(colors_.warn); }
	QColor badSoft() const { return soft(colors_.bad); }
	QColor control() const { return colors_.control; }
	QColor good() const { return colors_.good; }
	QColor warn() const { return colors_.warn; }
	QColor bad() const { return colors_.bad; }
	QColor grid() const { return colors_.grid; }
	QVariantList series() const;
	enum UnitFamily { Voltage, Current, Power, Speed, Temperature, Share, Rest, UnitFamilies };
	QVariantList unitTones() const;
	/* the place of a unit's colour in unitTones: "mV" as "V"; charge with the current, energy with the power; Rest: another
	 * unit, or none */
	Q_INVOKABLE static int unitFamily(const QString &unit);
	static QString monoFamily();

signals:
	void changed();
	void choiceChanged();

private:
	QColor soft(const QColor &tone) const; /* `tone` over the surface at SOFT_SHARE (dark) or SOFT_SHARE_LIGHT */
	static constexpr double SOFT_SHARE = 0.14, SOFT_SHARE_LIGHT = 0.08;
	bool darkNow() const; /* the look the choice asks for now */
	QString choice_;
	bool dark_ = true;
	ThemeColors colors_;
};
