/* SPDX-License-Identifier: Apache-2.0 */
/* The recordings in the app's folder (RecordingList, PhoneSession.recordings), newest first, for the list in Settings: each
 * its file's name, when it was begun, how long it is and its size. Read anew when the list is opened and when a recording
 * begins or ends (refresh): a file's head and tail alone (recording::estimate), so a day's recording costs no more than a
 * minute's. The one being written now says so, and cannot be shared or deleted. */
#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QString>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class RecordingList : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the recordings are PhoneSession's: PhoneSession.recordings")
	Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
	enum Role { NameRole = Qt::UserRole + 1, DetailRole, PathRole, RunningRole };

	explicit RecordingList(const QString &folder, QObject *parent = nullptr);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;
	int count() const { return int(files_.size()); }

	/* the file being written, or empty */
	void setRunning(const QString &path);
	Q_INVOKABLE void refresh();
	Q_INVOKABLE QString path(int row) const { return row >= 0 && row < files_.size() ? files_[row].path : QString(); }
	/* the file and the notes beside it; false: still there, or the one being written */
	Q_INVOKABLE bool remove(int row);
	void retranslate();

	/* "02:31", "1:02:31" */
	static QString lengthText(double seconds);
	/* "640 B", "12 KB", "2.7 MB" */
	static QString sizeText(qint64 bytes);
	/* "Today 16:28", "Yesterday 09:05", "2026-12-22 18:55" */
	static QString whenText(const QDateTime &at, const QDate &today);

signals:
	void countChanged();

private:
	struct File {
		QString path, name;
		QDateTime begun;
		double seconds = -1; /* no row yet, or not a recording */
		qint64 bytes = 0;
	};
	QString folder_, running_;
	QVector<File> files_;
};
