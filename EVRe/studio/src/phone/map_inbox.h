/* SPDX-License-Identifier: Apache-2.0 */
/* The maps other apps hand over (MapInbox, PhoneSession.inbox for QML): a map tapped in a chat, a mail or the files app, or
 * shared to EVRe Studio. Android's side (EvreOpen.java) copies the file at once into incoming/ of the app's own folder
 * (map.json, its name as the other app calls it in map.name), since the other app lends it for a moment only; look()
 * finds it there when the app comes to the front, or as the file comes in while the app shows.
 *
 * Nothing changes by itself: a file is `offered` with the device it describes and its registers' count, and the person
 * uses it (accept: it moves to maps/ of the same folder and stays in the list of maps) or not (dismiss: it is gone). A file that
 * is no map is offered too, with `problem` saying why, and the very map that is open now with `same`, so a tap in the other app
 * never ends in silence. */
#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class MapInbox : public QObject {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the maps handed over are PhoneSession's: PhoneSession.inbox")
	Q_PROPERTY(bool offered READ offered NOTIFY changed)
	Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
	Q_PROPERTY(QString device READ device NOTIFY changed)
	Q_PROPERTY(int registers READ registers NOTIFY changed)
	Q_PROPERTY(bool replaces READ replaces NOTIFY changed)
	Q_PROPERTY(bool same READ same NOTIFY changed)
	Q_PROPERTY(QString problem READ problem NOTIFY changed)

public:
	explicit MapInbox(const QString &folder, QObject *parent = nullptr);

	bool offered() const { return state_ != Nothing; }
	QString fileName() const { return fileName_; }
	QString device() const { return device_; }
	int registers() const { return registers_; }
	/* a map kept before under this file name, for the same device: this one takes its place */
	bool replaces() const { return state_ == Map && !target_.isEmpty() && replaces_; }
	/* the map open now, byte for byte, and one the app keeps itself: nothing to ask */
	bool same() const { return state_ == Map && same_; }
	/* the map open now (PhoneSession::loadMap) */
	void setOpen(const QString &file) { open_ = file; }
	/* why the file is no map, in the app's language; empty: it is one */
	QString problem() const;

	/* a file handed over since the last look, offered; the newest wins over one still offered */
	void look();
	/* the offered map kept: its file from now on, or empty when it could not be moved (it stays offered) */
	QString accept();
	Q_INVOKABLE void dismiss();
	/* the maps kept, by their names */
	QStringList kept() const;
	void retranslate() { emit changed(); }

signals:
	void changed();

private:
	enum State { Nothing, Map, Unreadable, NoMap, NoRegisters };
	QString incoming() const { return folder_ + QStringLiteral("/incoming/map.json"); }
	QString maps() const { return folder_ + QStringLiteral("/maps"); }
	void chooseTarget();
	bool isOpen() const;

	QString folder_, open_;
	QFileSystemWatcher watcher_;
	State state_ = Nothing;
	QString fileName_, device_, detail_, target_;
	int registers_ = 0;
	bool replaces_ = false, same_ = false;
};
