/* SPDX-License-Identifier: Apache-2.0 */
/* A combo box whose current text ends in "…" when the box is narrower: Qt's own is cut through a letter. */
#pragma once

#include <QComboBox>
#include <QStyleOptionComboBox>
#include <QStylePainter>

class ElidedComboBox : public QComboBox {
public:
	using QComboBox::QComboBox;

protected:
	void paintEvent(QPaintEvent *event) override {
		if (isEditable()) {
			QComboBox::paintEvent(event);
			return;
		}
		QStylePainter painter(this);
		QStyleOptionComboBox option;
		initStyleOption(&option);
		painter.drawComplexControl(QStyle::CC_ComboBox, option);
		const QRect field = style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, this);
		option.currentText = option.fontMetrics.elidedText(option.currentText, Qt::ElideRight, field.width() - 4);
		painter.drawControl(QStyle::CE_ComboBoxLabel, option);
	}
};
