/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's math lines (MathBook, PhoneSession.math): the desktop's (MathLines: the same formulas, kept under the same
 * key), as a list for the sheet that makes and changes them (MathSheet.qml), with what a phone's keyboard makes hard: the names
 * that fit what is typed (suggest, take), the names on the chart when nothing is typed yet, a formula checked as it is typed.
 * Registers only: a formula over a fast stream's channels is the desktop's.
 *
 * PhoneSession draws them (showMath) and samples the registers they read, also those not on the chart. */
#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <functional>

#include "model/math_lines.h"

class MathBook : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the math lines are PhoneSession's: PhoneSession.math")
	Q_PROPERTY(int count READ count NOTIFY changed)
	Q_PROPERTY(int shownCount READ shownCount NOTIFY changed)

public:
	enum Role { NameRole = Qt::UserRole + 1, UnitRole, FormulaRole, OnRole, ErrorRole, SeriesRole };
	static constexpr int SUGGESTIONS = 12;

	explicit MathBook(QObject *parent = nullptr);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;
	int count() const { return int(lines_.lines().size()); }
	int shownCount() const { return lines_.activeCount(); }

	const MathLines &lines() const { return lines_; }
	/* the map's: every formula compiled anew */
	void setRegisters(const QVector<RegDef> &registers);
	/* the names of the registers on the chart, offered first */
	void setOnChart(std::function<QStringList()> names) { onChart_ = std::move(names); }
	/* its colour among the theme's: from the end of them, as on the desktop (registers begin at the start) */
	static int series(int line) { return 1023 - line; }

	/* { ok, text }: "OK: reads SUPPLY_V, SUPPLY_I", or what is wrong with it */
	Q_INVOKABLE QVariantMap check(const QString &formula) const;
	/* { name, detail } for the word before the cursor, best first; no word: the registers on the chart */
	Q_INVOKABLE QVariantList suggest(const QString &formula, int cursor) const;
	/* { text, cursor }: `name` in place of the word at the cursor, a function with its brackets, the cursor inside */
	Q_INVOKABLE QVariantMap take(const QString &formula, int cursor, const QString &name) const;
	/* a name no line has: "P", "P2" */
	Q_INVOKABLE QString freeName() const;

	/* index -1: a new one; false: no name, or a formula that does not compile or reads nothing */
	Q_INVOKABLE bool save(int index, const QString &name, const QString &unit, const QString &formula);
	Q_INVOKABLE void remove(int index);
	Q_INVOKABLE void setOn(int index, bool on);
	void retranslate() { setRegisters(registers_); } /* the errors' words */

signals:
	void changed();

private:
	void renew(const std::function<void()> &change);
	static int wordStart(const QString &text, int cursor);

	MathLines lines_;
	QVector<RegDef> registers_;
	std::function<QStringList()> onChart_;
};
