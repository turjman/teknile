/* SPDX-License-Identifier: Apache-2.0 */
/* The language choice for QML (PhoneLanguage, a singleton): Settings' System / English / العربية, saved in "ui/language" as
 * the desktop's sidebar saves it (language.h) and, unlike there, applied at once: the translators and the direction
 * (language::apply), then `applied`, at which phone_app.cpp has every text said again (PhoneSession, PhoneHelp, and QML's own
 * by QQmlEngine::retranslate). Nothing is loaded again: the link, a list's place and the page open stay. */
#pragma once

#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class PhoneLanguage : public QObject {
	Q_OBJECT
	QML_ELEMENT
	QML_SINGLETON
	Q_PROPERTY(QStringList codes READ codes CONSTANT)
	Q_PROPERTY(QString choice READ choice WRITE setChoice NOTIFY changed)

public:
	explicit PhoneLanguage(QObject *parent = nullptr);

	QStringList codes() const;
	QString choice() const { return choice_; }
	void setChoice(const QString &code); /* saved and applied at once */

signals:
	void changed();
	void applying(); /* about to: a list whose place a new direction would lose notes it (Qt lays a ListView out again) */
	void applied(); /* another language than before is on: the texts are to be said again */

private:
	QString choice_;
};
