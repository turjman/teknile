/* SPDX-License-Identifier: Apache-2.0 */
/* The maps other apps hand over: see map_inbox.h. */
#include "phone/map_inbox.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include "model/device_map.h"

MapInbox::MapInbox(const QString &folder, QObject *parent) : QObject(parent), folder_(folder) {
	connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, &MapInbox::look);
}

QString MapInbox::problem() const {
	switch (state_) {
	case Unreadable: return tr("The file could not be read, or it is larger than a map can be (8 MB).");
	case NoMap: return tr("This file is not an EVRe map: %1").arg(detail_);
	case NoRegisters: return tr("There are no registers in this file. A bus file opens on the desktop only.");
	case Nothing:
	case Map: break;
	}
	return {};
}

void MapInbox::look() {
	/* watched from the first look on, and again when the folder went */
	const QFileInfo file(incoming());
	if (watcher_.directories().isEmpty() && QDir().mkpath(file.path())) watcher_.addPath(file.path());
	if (!file.exists()) return;
	/* a name from another app is only shown and made into a file name here, never followed as a path */
	QFile named(folder_ + QStringLiteral("/incoming/map.name"));
	fileName_ = named.open(QIODevice::ReadOnly) ? QString::fromUtf8(named.read(1024)).section(QLatin1Char('/'), -1).simplified() : QString();
	if (fileName_.isEmpty()) fileName_ = QStringLiteral("map.json");
	device_.clear();
	detail_.clear();
	target_.clear();
	registers_ = 0;
	replaces_ = same_ = false;
	DeviceMap map;
	/* Java leaves an empty file where it could not read the other app's */
	if (file.size() == 0) state_ = Unreadable;
	else if (!map.load(file.filePath(), detail_)) state_ = NoMap;
	else if (map.regs.isEmpty()) state_ = NoRegisters;
	else {
		state_ = Map;
		device_ = map.device;
		registers_ = int(map.regs.size());
		chooseTarget();
		same_ = isOpen();
	}
	emit changed();
}

bool MapInbox::isOpen() const {
	/* one opened through the picker is not the app's own and may go: that one is asked about, and kept */
	if (open_.isEmpty() || open_.startsWith(QLatin1String("content:"))) return false;
	QFile fresh(incoming()), open(open_);
	return fresh.open(QIODevice::ReadOnly) && open.open(QIODevice::ReadOnly) && fresh.size() == open.size() && fresh.readAll() == open.readAll();
}

/* maps/<its name>.json; one of that name for the same device is an older copy and is replaced, another device's stays and
 * this one gets a number */
void MapInbox::chooseTarget() {
	static const QRegularExpression unsafe(QStringLiteral("[^\\w \\-().]"), QRegularExpression::UseUnicodePropertiesOption);
	QString base = fileName_;
	if (base.endsWith(QLatin1String(".json"), Qt::CaseInsensitive)) base.chop(5);
	base = base.replace(unsafe, QStringLiteral("_")).left(80).trimmed();
	while (base.startsWith(QLatin1Char('.'))) base.remove(0, 1);
	if (base.isEmpty()) base = QStringLiteral("map");
	target_ = maps() + QLatin1Char('/') + base + QStringLiteral(".json");
	for (int i = 2; QFileInfo::exists(target_); ++i) {
		DeviceMap old;
		QString err;
		if (!old.load(target_, err) || old.device == device_) {
			replaces_ = true;
			return;
		}
		target_ = maps() + QLatin1Char('/') + base + QStringLiteral("_%1.json").arg(i);
	}
}

QString MapInbox::accept() {
	if (state_ != Map) return {};
	QDir().mkpath(maps());
	/* the older copy goes only once the new one is there beside it */
	const QString fresh = target_ + QStringLiteral(".new"), file = target_;
	QFile::remove(fresh);
	if (!QFile::rename(incoming(), fresh)) return {};
	QFile::remove(file);
	if (!QFile::rename(fresh, file)) {
		QFile::rename(fresh, incoming());
		return {};
	}
	dismiss();
	return file;
}

void MapInbox::dismiss() {
	QFile::remove(incoming());
	QFile::remove(folder_ + QStringLiteral("/incoming/map.name"));
	if (state_ == Nothing) return;
	state_ = Nothing;
	emit changed();
}

QStringList MapInbox::kept() const {
	QStringList files;
	const QDir folder(maps());
	for (const QString &name : folder.entryList({ QStringLiteral("*.json") }, QDir::Files, QDir::Name)) files << folder.filePath(name);
	return files;
}
