/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's language choice: see phone_language.h. */
#include "phone/phone_language.h"

#include <QCoreApplication>

#include "ui/language.h"

PhoneLanguage::PhoneLanguage(QObject *parent) : QObject(parent), choice_(language::saved()) {}

QStringList PhoneLanguage::codes() const { return language::codes(); }

void PhoneLanguage::setChoice(const QString &code) {
	if (code == choice_ || !language::codes().contains(code)) return;
	choice_ = code;
	language::save(code);
	emit changed();
	const QString wanted = language::resolve(code);
	if (wanted == language::current()) return;
	emit applying();
	language::apply(*QCoreApplication::instance(), wanted);
	emit applied();
}
