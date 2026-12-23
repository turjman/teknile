/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's Help: see phone_help.h. */
#include "phone/phone_help.h"

#include <QGuiApplication>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include "phone/phone_theme.h"
#include "ui/help_topics.h"
#include "ui/theme.h"

PhoneHelp::PhoneHelp(QObject *parent) : QObject(parent) {}

QStringList PhoneHelp::titles() const {
	QStringList list;
	for (int i = 0; i < help::phoneTopicCount(); ++i) list << help::phoneTitle(i);
	return list;
}

QString PhoneHelp::page(int index, bool dark) const {
	QString html = help::phonePage(index, Theme::colorsFor(dark));
	/* the code in a fixed-pitch font the phone has: Android knows none of the desktop's by name, and a map's columns stood
	 * out of line; the "\u25b6" of a button left out: Android draws it as an orange picture */
	static const QRegularExpression monospace(QStringLiteral("(['\"])Cascadia Mono\\1,Consolas,monospace"));
	html.replace(monospace, QStringLiteral("\\1%1\\1").arg(PhoneTheme::monoFamily()));
	html.remove(QStringLiteral("\u25b6 "));
	/* the code blocks wrapped: a line longer than the phone made the whole page slide sideways under the finger */
	if (html.isEmpty() || QGuiApplication::layoutDirection() != Qt::RightToLeft)
		return html.replace(QLatin1String("<pre style='"), QLatin1String("<pre style='white-space:pre-wrap; "));
	/* right to left: each block so, the code blocks left to right (HelpDialog::showTopic), carried by the HTML */
	QTextDocument document;
	document.setHtml(html);
	QTextCursor cursor(&document);
	for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
		QTextBlockFormat format = block.blockFormat();
		format.setLayoutDirection(format.nonBreakableLines() ? Qt::LeftToRight : Qt::RightToLeft);
		format.setNonBreakableLines(false);
		cursor.setPosition(block.position());
		cursor.setBlockFormat(format);
	}
	/* the document's own font in the body's style would set the page's size: the Text's font sets it, as in English */
	QString out = document.toHtml();
	static const QRegularExpression bodyFont(QStringLiteral("(<body[^>]*?) font-family:[^;]*; font-size:[^;]*;"));
	out.replace(bodyFont, QStringLiteral("\\1"));
	return out;
}
