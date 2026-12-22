/* SPDX-License-Identifier: Apache-2.0 */
/* The pinned registers: see pin_list.h. */
#include "phone/pin_list.h"

#include "phone/register_list.h"

PinList::PinList(RegisterList *registers, QObject *parent) : QAbstractListModel(parent), registers_(registers) {
	connect(registers_, &RegisterList::registerChanged, this, [this](int source, const QList<int> &roles) {
		const int row = int(sources_.indexOf(source));
		if (row >= 0) emit dataChanged(index(row), index(row), roles);
	});
}

int PinList::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : count(); }

QVariant PinList::data(const QModelIndex &index, int role) const {
	return index.isValid() && index.row() < sources_.size() ? registers_->value(sources_[index.row()], role) : QVariant();
}

QHash<int, QByteArray> PinList::roleNames() const { return registers_->roleNames(); }

void PinList::set(const QVector<int> &sources) {
	if (sources.isEmpty() && sources_.isEmpty()) return;
	beginResetModel();
	sources_ = sources;
	endResetModel();
	emit countChanged();
}

void PinList::add(int source) {
	beginInsertRows(QModelIndex(), count(), count());
	sources_ << source;
	endInsertRows();
	emit countChanged();
}

void PinList::remove(int source) {
	const int row = int(sources_.indexOf(source));
	if (row < 0) return;
	beginRemoveRows(QModelIndex(), row, row);
	sources_.removeAt(row);
	endRemoveRows();
	emit countChanged();
}
