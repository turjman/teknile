/* SPDX-License-Identifier: Apache-2.0 */
/* The registers pinned at the top of the Registers screen (PinList, a list model for QML): MAX_PINS at most, in the
 * order they were pinned, with the same roles as a register's row (RegisterList's, by the register's row in
 * RegisterModel), so a tile shows what the row shows and changes with it, also while a search or a fold hides the row.
 * PhoneSession pins and unpins and keeps them for the map; this class only holds them. */
#pragma once

#include <QAbstractListModel>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class RegisterList;

class PinList : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the pins are PhoneSession's: PhoneSession.pins")
	Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
	static constexpr int MAX_PINS = 8;

	explicit PinList(RegisterList *registers, QObject *parent = nullptr);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	int count() const { return int(sources_.size()); }
	const QVector<int> &sources() const { return sources_; }
	bool contains(int source) const { return sources_.contains(source); }
	void set(const QVector<int> &sources); /* another map's */
	void add(int source);
	void remove(int source);

signals:
	void countChanged();

private:
	RegisterList *registers_;
	QVector<int> sources_; /* rows in RegisterModel */
};
