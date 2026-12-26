/* SPDX-License-Identifier: Apache-2.0 */
/* The recordings in the app's folder: see recording_list.h. */
#include "phone/recording_list.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <algorithm>
#include <cmath>

#include "model/recording_file.h"

RecordingList::RecordingList(const QString &folder, QObject *parent) : QAbstractListModel(parent), folder_(folder) {}

int RecordingList::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(files_.size()); }

QHash<int, QByteArray> RecordingList::roleNames() const {
	return { { NameRole, "name" }, { DetailRole, "detail" }, { PathRole, "path" }, { RunningRole, "running" } };
}

QVariant RecordingList::data(const QModelIndex &index, int role) const {
	if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
	const File &file = files_[index.row()];
	const bool running = file.path == running_;
	switch (role) {
	case NameRole: return file.name;
	case PathRole: return file.path;
	case RunningRole: return running;
	case DetailRole: {
		QStringList parts{ whenText(file.begun, QDate::currentDate()) };
		if (running) parts << tr("recording now");
		else {
			if (file.seconds >= 0) parts << lengthText(file.seconds);
			parts << sizeText(file.bytes);
		}
		if (!QGuiApplication::isRightToLeft()) return parts.join(QStringLiteral(" · "));
		/* the same order in every row, and "16 KB" and a date each in one piece: after "Today" in Arabic it read "KB 16" */
		for (QString &part : parts)
			if (!part.isRightToLeft()) part = QChar(0x2066) + part + QChar(0x2069);
		return QChar(0x200F) + parts.join(QStringLiteral(" · "));
	}
	default: return {};
	}
}

void RecordingList::setRunning(const QString &path) {
	running_ = path.isEmpty() ? QString() : QFileInfo(path).absoluteFilePath();
	refresh();
}

void RecordingList::refresh() {
	QVector<File> fresh;
	for (const QFileInfo &info : QDir(folder_).entryInfoList({ QStringLiteral("*.csv") }, QDir::Files)) {
		File file{ info.absoluteFilePath(), info.fileName(), {}, -1, info.size() };
		/* its name has the time it began (startRecord); a file put there by hand has its own */
		file.begun = QDateTime::fromString(info.completeBaseName().mid(5, 15), QStringLiteral("yyyyMMdd_HHmmss"));
		if (!info.fileName().startsWith(QLatin1String("evre_")) || !file.begun.isValid()) file.begun = info.lastModified();
		recording::Estimate estimate;
		QString error;
		if (file.path != running_ && recording::estimate(file.path, estimate, error) && estimate.rows > 0)
			file.seconds = std::max(0.0, estimate.lastTime - estimate.firstTime);
		fresh << file;
	}
	std::sort(fresh.begin(), fresh.end(), [](const File &a, const File &b) { return a.begun != b.begun ? a.begun > b.begun : a.name > b.name; });
	beginResetModel();
	files_ = fresh;
	endResetModel();
	emit countChanged();
}

bool RecordingList::remove(int row) {
	if (row < 0 || row >= files_.size() || files_[row].path == running_) return false;
	const QString path = files_[row].path;
	if (!QFile::remove(path) && QFileInfo::exists(path)) return false;
	QFile::remove(recording::notesPath(path));
	beginRemoveRows({}, row, row);
	files_.removeAt(row);
	endRemoveRows();
	emit countChanged();
	return true;
}

void RecordingList::retranslate() {
	if (!files_.isEmpty()) emit dataChanged(index(0), index(int(files_.size()) - 1), { DetailRole });
}

QString RecordingList::lengthText(double seconds) {
	const qint64 s = std::llround(seconds);
	const QLatin1Char zero('0');
	return s < 3600 ? QStringLiteral("%1:%2").arg(s / 60, 2, 10, zero).arg(s % 60, 2, 10, zero)
			: QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, zero).arg(s % 60, 2, 10, zero);
}

QString RecordingList::sizeText(qint64 bytes) {
	if (bytes < 1000) return QStringLiteral("%1 B").arg(bytes);
	if (bytes < 1000 * 1000) return QStringLiteral("%1 KB").arg(std::llround(double(bytes) / 1e3));
	if (bytes < 1000 * 1000 * 1000) return QStringLiteral("%1 MB").arg(double(bytes) / 1e6, 0, 'f', 1);
	return QStringLiteral("%1 GB").arg(double(bytes) / 1e9, 0, 'f', 1);
}

QString RecordingList::whenText(const QDateTime &at, const QDate &today) {
	const QString clock = at.time().toString(QStringLiteral("HH:mm"));
	if (at.date() == today) return tr("Today %1").arg(clock);
	if (at.date().addDays(1) == today) return tr("Yesterday %1").arg(clock);
	return at.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}
