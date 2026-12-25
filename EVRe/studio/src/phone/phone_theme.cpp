/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's theme: see phone_theme.h. */
#include "phone/phone_theme.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QHash>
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

QVariantList PhoneTheme::unitTones() const {
	/* by UnitFamily; the light look's are darker steps of the same hues */
	static const QColor onDark[UnitFamilies] = { QColor(0x33, 0x8C, 0xED), QColor(0xE7, 0x66, 0x24), QColor(0x00, 0xA8, 0x88),
		QColor(0xD2, 0x8E, 0x05), QColor(0xE2, 0x4D, 0x8B), QColor(0x0A, 0xAC, 0x23), QColor(0x98, 0x87, 0xEF) };
	static const QColor onLight[UnitFamilies] = { QColor(0x25, 0x7D, 0xE0), QColor(0xD9, 0x58, 0x1A), QColor(0x00, 0x93, 0x7A),
		QColor(0xB0, 0x78, 0x00), QColor(0xD6, 0x51, 0x8A), QColor(0x00, 0x8A, 0x17), QColor(0x6A, 0x4C, 0xE2) };
	QVariantList list;
	for (const QColor &color : dark_ ? onDark : onLight) list.append(color);
	return list;
}

int PhoneTheme::unitFamily(const QString &unit) {
	static const QHash<QString, int> families{ { QStringLiteral("V"), Voltage }, { QStringLiteral("A"), Current },
		{ QStringLiteral("Ah"), Current }, { QStringLiteral("W"), Power }, { QStringLiteral("Wh"), Power }, { QStringLiteral("VA"), Power },
		{ QStringLiteral("var"), Power }, { QStringLiteral("J"), Power }, { QStringLiteral("Hz"), Speed }, { QStringLiteral("rpm"), Speed },
		{ QStringLiteral("rad/s"), Speed }, { QStringLiteral("m/s"), Speed }, { QStringLiteral("km/h"), Speed },
		{ QStringLiteral("°C"), Temperature }, { QStringLiteral("°F"), Temperature }, { QStringLiteral("K"), Temperature },
		{ QStringLiteral("degC"), Temperature }, { QStringLiteral("%"), Share } };
	const QString name = unit.trimmed();
	const auto whole = families.constFind(name);
	if (whole != families.constEnd()) return *whole;
	/* an SI prefix before a unit that takes one ("mV", "kHz"; both letters written for micro) */
	if (name.size() > 1 && QStringLiteral("GMkmuµμnp").contains(name[0])) {
		const auto scaled = families.constFind(name.mid(1));
		if (scaled != families.constEnd() && *scaled <= Speed && !name.contains(QLatin1Char('/')) && name.mid(1) != QLatin1String("rpm")) return *scaled;
	}
	return Rest;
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
