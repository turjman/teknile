/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's theme: see phone_theme.h. */
#include "phone/phone_theme.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSettings>
#include <QStyleHints>
#include <algorithm>
#include <cmath>

namespace {
const QString DARK_KEY = QStringLiteral("ui/dark"); /* the desktop's key (main.cpp); not there: as the phone */
const QString SYSTEM = QStringLiteral("system"), LIGHT = QStringLiteral("light"), DARK = QStringLiteral("dark");

int testSystemDark = -1; /* setSystemDarkForTests: 0 or 1 */

/* the phone's look now; a system that does not say (Unknown): dark, the app's own at first */
bool systemDark() {
	if (testSystemDark >= 0) return testSystemDark == 1;
	return QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
}

QString savedChoice() {
	const QVariant saved = QSettings().value(DARK_KEY);
	return !saved.isValid() ? SYSTEM : saved.toBool() ? DARK : LIGHT;
}
} // namespace

QString PhoneTheme::monoFamily() {
	static const QString family = [] {
		const QStringList have = QFontDatabase::families();
		for (const char *name : { "Droid Sans Mono", "Cutive Mono", "Noto Sans Mono", "Consolas", "DejaVu Sans Mono",
					 "Liberation Mono" }) {
			const QString wanted = QString::fromLatin1(name);
			if (have.contains(wanted, Qt::CaseInsensitive) && QFontDatabase::isFixedPitch(wanted)) return wanted;
		}
		return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
	}();
	return family;
}

PhoneTheme::PhoneTheme(QObject *parent)
	: QObject(parent), choice_(savedChoice()), dark_(darkNow()), colors_(Theme::colorsFor(dark_)) {
	connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &PhoneTheme::followSystem);
}

bool PhoneTheme::darkNow() const { return choice_ == SYSTEM ? systemDark() : choice_ == DARK; }

void PhoneTheme::setSystemDarkForTests(bool dark) { testSystemDark = dark ? 1 : 0; }

void PhoneTheme::setChoice(const QString &choice) {
	if (choice == choice_ || (choice != SYSTEM && choice != LIGHT && choice != DARK)) return;
	choice_ = choice;
	if (choice == SYSTEM) QSettings().remove(DARK_KEY);
	else QSettings().setValue(DARK_KEY, choice == DARK);
	emit choiceChanged();
	followSystem();
}

/* the look the choice asks for, when it is not the one shown */
void PhoneTheme::followSystem() {
	const bool dark = darkNow();
	if (dark == dark_) return;
	dark_ = dark;
	colors_ = Theme::colorsFor(dark);
	emit changed();
}

QColor PhoneTheme::soft(const QColor &tone) const {
	const double k = dark_ ? SOFT_SHARE : SOFT_SHARE_LIGHT;
	const QColor &under = colors_.surface;
	auto mix = [k](int a, int b) { return int(std::lround(b + (a - b) * k)); };
	return QColor(mix(tone.red(), under.red()), mix(tone.green(), under.green()), mix(tone.blue(), under.blue()));
}

QVariantList PhoneTheme::series() const {
	QVariantList list;
	for (const QColor &color : colors_.series) list.append(color);
	return list;
}

QString PhoneTheme::breakable(const QString &text) {
	static const QRegularExpression longName(QStringLiteral("\\S{25,}"));
	QString out;
	qsizetype end = 0;
	for (auto it = longName.globalMatch(text); it.hasNext();) {
		const QRegularExpressionMatch match = it.next();
		out += QStringView(text).mid(end, match.capturedStart() - end);
		for (const QChar c : match.captured()) {
			out += c;
			if (c == QLatin1Char('_') || c == QLatin1Char('/') || c == QLatin1Char('\\')) out += QChar(0x200B);
		}
		end = match.capturedEnd();
	}
	out += QStringView(text).mid(end);
	const bool arabic = std::any_of(out.cbegin(), out.cend(), [](QChar c) { return c.script() == QChar::Script_Arabic; });
	return arabic && !out.isRightToLeft() ? QChar(0x200F) + out : out;
}
