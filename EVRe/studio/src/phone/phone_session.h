/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's session (PhoneSession, a singleton for QML): what MainWindow does with the engine, the phone's part of it
 * again (Q-6), so the desktop's window stays as it is. It owns the IoEngine on its thread, the map and its
 * RegisterModel, the USB ports (PortList) and the Log (LogModel).
 *
 *   the map       from the app's maps (maps/ beside the program, the APK's assets:/maps on Android), example_device.json
 *                 first, then the ones kept from other apps, or a file the picker gives (a content:// path on Android); the
 *                 last one opens at the next start
 *   the inbox     a map another app hands over (a chat, a mail, the files app: MapInbox), looked for at the start and each
 *                 time the app comes to the front; MapSheet asks, useOfferedMap keeps the file and opens it
 *   the link      a USB device (AndroidUsbLink through the UsbBridge: Android's, or the test's fake) or TCP (host,
 *                 port, a token: saved only with Remember, once the device has taken it, by the system's own encryption
 *                 (TokenVault), and dropped when the device refuses it); its states below, each with its words for the drawer and the
 *                 header's pill; Reconnect by itself tries again 0.5 s after a lost link and every 2 s after a failed
 *                 try, as the desktop does, except after a refused token, a device that wants one, or a refused USB
 *                 permission: those would only be refused again, so the link stays closed until Connect
 *   at the start  the last device connected to by itself (startLink, called once by Main.qml; connectAtStart, a switch, on by
 *                 default): the newest of recent, under the map opened last. Not after a Disconnect, the last thing done,
 *                 nor with no device yet. A USB one that is not plugged in is waited for (waitingFor), looked for every
 *                 AWAIT_MS; one that wants its token is tried with the one remembered, else startLink says so, and the
 *                 Connect page opens on it.
 *                 Until such a try has come through it is quiet: no notification, and a back closes the app
 *   recent        the last devices that answered (their DEVICE_ID was read), newest first, RECENTS at most: a TCP address
 *                 or a USB device's IDs, with the map it answered under, so a tap brings both back (connectRecent).
 *                 Whether one wants a token is kept here, the token not: it is the vault's, or asked for again. Saved in phone/recents
 *   an answer     a link counts as up (Connected, green) once the device has answered something on it, not when it opens: a
 *                 gateway, or adb's port forward, takes a connection whose device is off and closes it, or stays silent. Until
 *                 then the state and its words stay what they were (Connecting, Reconnecting), and nothing is emptied; after
 *                 SILENT_MS the drawer says that nothing answers. A link that was up and answers nothing for as long is
 *                 `silent`: "No answer" in the header, amber
 *   a lost link   the last values stay, greyed, in their rows (sync leaves a row alone that the engine emptied for the new
 *                 link, until its first value), the rows' own "not refreshed" waits (RegisterList::setTelling), the chart
 *                 stands still (ChartItem::stopClock): back, everything goes on in place. valuesKept: there are such values
 *   polling       on or off and its interval; the measured rate twice a second while connected
 *   link health   as the desktop's status bar, twice a second while connected (healthText: "Latency 0.8 ms · TX 271 ·
 *                 RX 271 · Timeouts 0 · Errors 0 · Bad frames 0", the engine's counters, evre::Master::Stats); while
 *                 timeouts, error answers or bad frames rise (any in the last QUIET_MS) linkTroubled is on and
 *                 troubleText says how many of each came in that time: the pill turns to the warning colour, the
 *                 drawer says why. After QUIET_MS with none, it is off again
 *   writes        Allow writes (off at every start, as on the desktop); write(row, text) is MainWindow::onWriteRequested's
 *                 path: encodeValue, the map's limits and a danger register asked first (writeQuestion), the write, and
 *                 the engine reads it back, so the card shows what the device holds; writeAnswered says how it went
 *   registers     RegisterList, the Registers screen's rows over the RegisterModel; the values copied from the engine's
 *                 table by sync(), once a frame of the window (afterAnimating), at the desktop's pace (ui/valueRate);
 *                 Plot (setPlot) with the desktop's limit of lines and its message (notice)
 *   pins          the registers pinned as tiles over the list (PinList, setPin), in the order they were pinned, PinList's
 *                 MAX_PINS at most; kept per map as their keys (address and slave) in phone/pins/<the map's device name>
 *                 and read again with the map
 *   the chart     the Chart screen's ChartItem (setChart, by ChartScreen.qml): a line per plotted register, in the
 *                 theme's next series colour as the desktop gives them (ChartTab::plotRegister), named and with its
 *                 unit; sync() hands it each poll's samples (engine takeSamples, as MainWindow::sync) on the engine's
 *                 clock; Unplot (unplotLine, the legend's chip) takes the register off as the card's menu does. A
 *                 disconnect keeps the lines and their samples, as on the desktop
 *                 The lines (the fast ones too) are kept per map, in their order and colours (phone/plotted/<the map's
 *                 device name>), and on the chart again with the map, as is the time window (phone/chartWindow). A fast
 *                 line that comes back does not switch its stream on in the device: fastOff names the streams that wait,
 *                 the Chart screen says so with a button (turnFastOn)
 *   the Monitor   the frames on the link (FrameLog, `frames`): the engine writes them (IoEngine::setMonitor) only while
 *                 the Monitor screen shows (monitorShown) and they are not paused; sync() takes them once a frame
 *   fast lines    a map's streams (Fast EVRe): a channel plotted (setFastPlot) switches its stream on, the last one
 *                 taken off switches it off; the blocks (engine takeFastBlocks) go into the stream's store (fast::Store,
 *                 as ChartView::appendFast, its marks as markFast), kept for the chart's memory; the chart bins them
 *                 by ChartData::binFast
 *   the ID        DEVICE_ID read when the link opens (the engine's); a read that gets no answer is tried again
 *                 ID_RETRIES times, ID_RETRY_MS apart (a board still booting when the link comes back), "reading the
 *                 device ID…" meanwhile; a refusal (permission denied) is not tried again: it is the token's
 *   recording     a CSV of every logged register into the app's own folder (recordingsFolder, A-8): a real path, so a
 *                 recording's notes can go beside it; its time so far (recordTime, the Record button's) by a timer of
 *                 its own, and a word (notice) when it is saved or did not start
 *   the system    while a link is wanted, Android's foreground service with its notification (the link's state, and
 *                 the recording's time once a second), so both go on with the screen off; the screen kept on while
 *                 connected (keepScreenOn, android/keepScreenOn, on by default); the orientation a screen asks for
 *                 (Main.qml, A-16); the status bar in the header's colour (statusBarColor, bound to the theme
 *                 by Main.qml), its icons dark on a light one; a short buzz when a link comes up and when the device takes a write; motion
 *                 off when Android's animations are removed (read at the start and each time the app comes back).
 *                 Through SystemBridge (phone_system.h): Android's, or a test's
 *
 *   the language  a text that is kept (the link's line, the device's, the recording's) is kept as how it is said (Words), so
 *                 retranslate() says it again in the language chosen (PhoneLanguage). The Log's lines stay as they were
 *                 written, as in a file; so does the reason a link gave for closing, until its next try
 *
 * QML only calls it on the window's thread; the engine is reached by post() and answers by queued signals, as
 * MainWindow does. Every text through tr() in this class's context. */
#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <functional>

#include "evre/master.h"
#include "model/device_map.h"
#include "model/fast_store.h"
#include "phone/chart_item.h"
#include "io/token_vault.h"
#include "phone/frame_log.h"
#include "phone/map_inbox.h"
#include "phone/math_book.h"
#include "phone/recording_list.h"
#include "phone/recording_view.h"
#include "phone/log_model.h"
#include "phone/pin_list.h"
#include "phone/port_list.h"
#include "phone/register_list.h"
#include "phone/phone_system.h"
#include "ui/value_pace.h"

class IoEngine;
class QQuickWindow;
class QThread;
class RegisterModel;
namespace evre {
class UsbBridge;
}

class PhoneSession : public QObject {
	Q_OBJECT
	QML_ELEMENT
	QML_SINGLETON
	Q_PROPERTY(State state READ state NOTIFY linkChanged)
	Q_PROPERTY(bool wantConnected READ wantConnected NOTIFY linkChanged)
	Q_PROPERTY(QString pillText READ pillText NOTIFY linkChanged)
	Q_PROPERTY(QString linkText READ linkText NOTIFY linkChanged)
	Q_PROPERTY(QString linkDetail READ linkDetail NOTIFY linkChanged)
	Q_PROPERTY(QString connectText READ connectText NOTIFY linkChanged)
	Q_PROPERTY(int deviceId READ deviceId NOTIFY deviceChanged)
	Q_PROPERTY(QString deviceText READ deviceText NOTIFY deviceChanged)
	Q_PROPERTY(QString deviceWarning READ deviceWarning NOTIFY deviceChanged)
	Q_PROPERTY(QString mapName READ mapName NOTIFY mapChanged)
	Q_PROPERTY(QString mapFile READ mapFile NOTIFY mapChanged)
	Q_PROPERTY(QString mapText READ mapText NOTIFY mapChanged)
	Q_PROPERTY(QString mapError READ mapError NOTIFY mapChanged)
	Q_PROPERTY(QStringList mapNames READ mapNames NOTIFY mapsChanged)
	Q_PROPERTY(QStringList mapFiles READ mapFiles NOTIFY mapsChanged)
	Q_PROPERTY(MapInbox *inbox READ inbox CONSTANT)
	Q_PROPERTY(bool canRemember READ canRemember CONSTANT)
	Q_PROPERTY(RecordingList *recordings READ recordings CONSTANT)
	Q_PROPERTY(bool canShare READ canShare CONSTANT)
	Q_PROPERTY(RecordingView *viewer READ viewer CONSTANT)
	Q_PROPERTY(MathBook *math READ math CONSTANT)
	Q_PROPERTY(bool tcp READ tcp WRITE setTcp NOTIFY settingsChanged)
	Q_PROPERTY(QString host READ host NOTIFY settingsChanged)
	Q_PROPERTY(int port READ port NOTIFY settingsChanged)
	Q_PROPERTY(QString usbDevice READ usbDevice NOTIFY settingsChanged)
	Q_PROPERTY(int baud READ baud NOTIFY settingsChanged)
	Q_PROPERTY(QVariantList baudRates READ baudRates CONSTANT)
	Q_PROPERTY(QVariantList recents READ recents NOTIFY recentsChanged)
	Q_PROPERTY(bool autoReconnect READ autoReconnect WRITE setAutoReconnect NOTIFY settingsChanged)
	Q_PROPERTY(bool connectAtStart READ connectAtStart WRITE setConnectAtStart NOTIFY settingsChanged)
	Q_PROPERTY(bool valuesKept READ valuesKept NOTIFY linkChanged)
	Q_PROPERTY(bool silent READ silent NOTIFY linkChanged)
	Q_PROPERTY(bool wasUp READ wasUp NOTIFY linkChanged)
	Q_PROPERTY(QString waitingFor READ waitingFor NOTIFY linkChanged)
	Q_PROPERTY(bool polling READ polling WRITE setPolling NOTIFY settingsChanged)
	Q_PROPERTY(int intervalMs READ intervalMs WRITE setIntervalMs NOTIFY settingsChanged)
	Q_PROPERTY(double pollHz READ pollHz NOTIFY statsChanged)
	/* what the header says: the frames a second while the device sends by itself, else the polls */
	Q_PROPERTY(double shownHz READ shownHz NOTIFY statsChanged)
	Q_PROPERTY(bool autoSend READ autoSend WRITE setAutoSend NOTIFY autoSendChanged)
	Q_PROPERTY(bool autoSendOffered READ autoSendOffered NOTIFY autoSendChanged)
	Q_PROPERTY(QVariantList autoSendRates READ autoSendRates NOTIFY autoSendChanged)
	Q_PROPERTY(int autoSendHz READ autoSendHz WRITE setAutoSendHz NOTIFY autoSendChanged)
	Q_PROPERTY(QString autoSendText READ autoSendText NOTIFY autoSendTextChanged)
	Q_PROPERTY(bool autoSendShort READ autoSendShort NOTIFY autoSendTextChanged)
	Q_PROPERTY(QString pollText READ pollText NOTIFY statsChanged)
	Q_PROPERTY(QString healthText READ healthText NOTIFY healthChanged)
	Q_PROPERTY(bool linkTroubled READ linkTroubled NOTIFY healthChanged)
	Q_PROPERTY(QString troubleText READ troubleText NOTIFY healthChanged)
	Q_PROPERTY(bool writesEnabled READ writesEnabled WRITE setWritesEnabled NOTIFY settingsChanged)
	Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
	Q_PROPERTY(QString recordFile READ recordFile NOTIFY recordingChanged)
	Q_PROPERTY(QString recordText READ recordText NOTIFY recordingChanged)
	Q_PROPERTY(QString recordTime READ recordTime NOTIFY recordTimeChanged)
	Q_PROPERTY(PortList *ports READ ports CONSTANT)
	Q_PROPERTY(LogModel *log READ log CONSTANT)
	Q_PROPERTY(RegisterList *registerList READ registerList CONSTANT)
	Q_PROPERTY(RegisterList *plotList READ plotList CONSTANT)
	Q_PROPERTY(PinList *pins READ pins CONSTANT)
	Q_PROPERTY(bool pinHintSeen READ pinHintSeen WRITE setPinHintSeen NOTIFY settingsChanged)
	Q_PROPERTY(bool connected READ connected NOTIFY linkChanged)
	Q_PROPERTY(ChartItem *chart READ chart WRITE setChart NOTIFY chartChanged)
	Q_PROPERTY(FrameLog *frames READ frames CONSTANT)
	Q_PROPERTY(bool monitorShown READ monitorShown WRITE setMonitorShown NOTIFY monitorChanged)
	Q_PROPERTY(bool monitoring READ monitoring NOTIFY monitorChanged)
	Q_PROPERTY(QVariantList fastChannels READ fastChannels NOTIFY fastChanged)
	Q_PROPERTY(QString fastOff READ fastOff NOTIFY fastChanged)
	Q_PROPERTY(int tab READ tab WRITE setTab NOTIFY settingsChanged)
	Q_PROPERTY(bool keepScreenOn READ keepScreenOn WRITE setKeepScreenOn NOTIFY settingsChanged)
	Q_PROPERTY(bool chartHintSeen READ chartHintSeen WRITE setChartHintSeen NOTIFY settingsChanged)
	Q_PROPERTY(bool chartLanes READ chartLanes WRITE setChartLanes NOTIFY settingsChanged)
	Q_PROPERTY(bool chartTurned READ chartTurned WRITE setChartTurned NOTIFY settingsChanged)
	Q_PROPERTY(bool monitorTurned READ monitorTurned WRITE setMonitorTurned NOTIFY settingsChanged)
	Q_PROPERTY(QString serviceText READ serviceText NOTIFY systemChanged)
	Q_PROPERTY(bool screenKeptOn READ screenKeptOn NOTIFY systemChanged)
	Q_PROPERTY(QString orientation READ orientation WRITE setOrientation NOTIFY systemChanged)
	Q_PROPERTY(QColor statusBarColor READ statusBarColor WRITE setStatusBarColor NOTIFY systemChanged)
	Q_PROPERTY(bool motion READ motion NOTIFY systemChanged)
	Q_PROPERTY(QStringList foldedGroups READ foldedGroups NOTIFY foldsChanged)

public:
	/* Off: no link, none wanted. Waiting: Android's permission dialog for the USB device is up. Connecting: a try under
	 * way. Connected. Reconnecting: lost or refused, the next try comes by itself. Closed: lost or refused, and no try
	 * comes (linkText says why) */
	enum State { Off, Waiting, Connecting, Connected, Reconnecting, Closed };
	Q_ENUM(State)
	static constexpr int TIMEOUT_MS = 500;           /* an answer's time, the desktop's default */
	static constexpr int RECONNECT_LOST_MS = 500;    /* a link that was up: again soon */
	static constexpr int RECONNECT_FAILED_MS = 2000; /* a try that failed: not faster than this */
	static constexpr int TELL_MS = 1000;             /* past the time a value goes stale: a link up has polled every row */
	static constexpr int SILENT_MS = 3000;           /* no answer for this long is said */
	static constexpr int ANSWER_MS = 50;             /* a link just open: its first answer looked for this often */
	static constexpr int AWAIT_MS = 1000;            /* a USB device waited for: looked for this often */
	static constexpr int STATS_MS = 500;
	static constexpr int RECORD_TIME_MS = 250; /* the Record button's time looked at: its second changes on time */
	static constexpr int SAVE_MS = 500;      /* a pinch's window saved once it rests */
	static constexpr int QUIET_MS = 5000;    /* no timeout, error or bad frame for this long: the link is well again */
	static constexpr int SYNC_IDLE_MS = 50;  /* no frame drawn for this long: sync() by the timer (nothing moves) */
	static constexpr int RECENTS = 5;        /* devices kept in the Connect drawer's Recent */
	static constexpr int ID_RETRIES = 3;     /* a DEVICE_ID read without an answer: tried again this often */
	static constexpr int ID_RETRY_MS = 1000;
	/* a fast line's id on the chart: past every register's (regKey: 24 bits), 256 channels a stream */
	static constexpr int FAST_LINE = 1 << 28;
	static int fastLineId(int stream, int channel) { return FAST_LINE + stream * 256 + channel; }

	explicit PhoneSession(QObject *parent = nullptr);
	~PhoneSession() override;

	State state() const { return state_; }
	bool wantConnected() const { return wantConnected_; }
	QString pillText() const;
	QString linkText() const { return linkText_; }
	QString linkDetail() const { return linkDetail_; }
	QString connectText() const;
	int deviceId() const { return deviceId_; }
	QString deviceText() const { return deviceText_; }
	QString deviceWarning() const { return deviceWarning_; }
	QString mapName() const { return map_.device; }
	QString mapFile() const { return mapFile_; }
	QString mapText() const;
	QString mapError() const { return mapError_; }
	QStringList mapNames() const { return mapNames_; }
	QStringList mapFiles() const { return mapFiles_; }
	MapInbox *inbox() const { return inbox_; }
	RecordingList *recordings() const { return recordings_; }
	RecordingView *viewer() const { return viewer_; }
	MathBook *math() const { return math_; }
	/* the place in `math` of a line of the chart, -1: not a math line */
	Q_INVOKABLE static int mathIndex(int lineId) {
		return lineId >= MathLines::FIRST_CHART_KEY && lineId < FAST_LINE ? lineId - MathLines::FIRST_CHART_KEY : -1;
	}
	bool canShare() const; /* on Android */
	/* the system has a safe place for a token */
	bool canRemember() const { return TokenVault::current() != nullptr; }
	bool tcp() const { return tcp_; }
	void setTcp(bool tcp);
	QString host() const { return host_; }
	int port() const { return port_; }
	QString usbDevice() const { return usbDevice_; }
	int baud() const { return baud_; }
	QVariantList baudRates() const;
	bool autoReconnect() const { return autoReconnect_; }
	void setAutoReconnect(bool on);
	bool connectAtStart() const { return connectAtStart_; }
	void setConnectAtStart(bool on);
	/* values were read from the last link, for this map: they stay on the screens */
	bool valuesKept() const { return !valuesOf_.isEmpty(); }
	/* the link is up, polls go out, and nothing has come back for SILENT_MS */
	bool silent() const { return silent_; }
	bool wasUp() const { return wasUp_; }
	/* the USB device the start waits for, by its name; empty: none */
	QString waitingFor() const { return awaited_.name; }
	bool polling() const { return polling_; }
	void setPolling(bool on);
	int intervalMs() const { return intervalMs_; }
	void setIntervalMs(int ms);
	double pollHz() const { return pollHz_; }
	double shownHz() const { return autoSendTaken_ > 0 ? autoSendComes_ : pollHz_; }
	/* the device sends its read-only values by itself (STUDIO.md 13.8): off at every start and at Disconnect, since it
	 * writes the device's CONFIG; a lost link keeps it. Offered once the device's STATUS says that it can */
	bool autoSend() const { return autoSendAsked_; }
	void setAutoSend(bool on);
	bool autoSendOffered() const { return connected_ && autoSendCap_ == 1; }
	/* the rates the map's device makes, fastest first, and the one chosen (saved), or the nearest under it */
	QVariantList autoSendRates() const;
	int autoSendHz() const;
	void setAutoSendHz(int hz);
	/* why it is not offered, what it does, or what comes; autoSendShort: less comes than was asked */
	QString autoSendText() const;
	bool autoSendShort() const;
	QString pollText() const;
	QString healthText() const { return healthText_; }
	bool linkTroubled() const { return !troubles_.isEmpty(); }
	QString troubleText() const { return troubleText_; }
	bool writesEnabled() const;
	void setWritesEnabled(bool on);
	bool recording() const { return recording_; }
	QString recordFile() const { return recordFile_; }
	QString recordText() const { return recordText_; }
	QString recordTime() const { return recordTime_; } /* "00:12", "1:02:03"; empty while none runs */
	PortList *ports() const { return ports_; }
	LogModel *log() const { return log_; }
	RegisterList *registerList() const { return list_; }
	RegisterList *plotList() const { return plotList_; } /* the registers a line can be made of, for the Chart's sheet */
	PinList *pins() const { return pins_; }
	bool connected() const { return connected_; }
	ChartItem *chart() const { return chart_; }
	FrameLog *frames() const { return frames_; }
	bool monitorShown() const { return monitorShown_; }
	void setMonitorShown(bool shown);
	bool monitoring() const { return monitoring_; } /* the engine writes the frames now */
	void setChart(ChartItem *chart);
	/* the map's streams' channels for the Chart screen's Fast lines menu: { stream, channel, name ("ADC.I_LOAD"), unit,
	 * plotted (on the chart, its stream switched on) } */
	QVariantList fastChannels() const;
	/* the streams whose lines are on the chart and that are not switched on (lines come back at a start, a stream the
	 * device stopped), by their names; and those switched on, by the chart's button */
	QString fastOff() const;
	Q_INVOKABLE void turnFastOn();
	const fast::Store *fastStore(int stream) const { return stores_.value(stream).get(); }
	RegisterModel *registers() const { return model_; }
	const DeviceMap &map() const { return map_; }

	/* the link: each saves what it was given (but the token), then connects; a try already under way is replaced */
	Q_INVOKABLE void connectUsb(const QString &device, int baud);
	/* remember: the token is kept once the device has taken it; with an empty one, the one kept is used */
	Q_INVOKABLE void connectTcp(const QString &host, int port, const QString &token, bool remember = false);
	/* a token is kept for this address; and it dropped (Remember unticked) */
	Q_INVOKABLE bool tokenKept(const QString &host, int port) const;
	Q_INVOKABLE void forgetToken(const QString &host, int port);
	/* the app opened: the last device connected to (once a run, see above); true: it wants its token and none is kept,
	 * so the Connect page asks for it (recents' first) */
	Q_INVOKABLE bool startLink();
	/* the devices that answered before, newest first: { usb, name (the map's device), host, port, ids ("0483:5740"),
	 * plugged (a USB one is there now), token (it wanted one) } */
	QVariantList recents() const;
	/* one of them connected to again, under the map it answered with; false: not connected to, a USB device that is
	 * not plugged in, or one that wants its token (its map is loaded, the token typed goes with connectTcp) */
	Q_INVOKABLE bool connectRecent(int index);
	/* the newest of them connected to again by one tap on the Registers' strip, under the map open now (another one opened
	 * meanwhile is what the person wants to see, as at the start); false: it wants its token, or is not plugged in */
	Q_INVOKABLE bool connectLast();
	Q_INVOKABLE void forgetRecent(int index);
	Q_INVOKABLE void disconnectLink(); /* Disconnect, Cancel and Stop reconnecting: no try comes by itself */
	/* a map file: a path, a file: URL or a content:// one from the picker; false (and mapError) when it did not load */
	Q_INVOKABLE bool loadMap(const QString &file);
	/* the map another app handed over kept in the app's folder and opened; false: it could not be kept (it stays offered) */
	Q_INVOKABLE bool useOfferedMap();
	Q_INVOKABLE void refreshPorts();
	Q_INVOKABLE void startRecord();
	Q_INVOKABLE void stopRecord();
	Q_INVOKABLE void shareRecording(const QString &path);
	/* read into the viewer, the live chart's lines chosen by their names */
	Q_INVOKABLE void openRecording(const QString &path);

	/* the write sheet; row: RegisterModel's (RegisterList's `source`) */
	Q_INVOKABLE QString editText(int row) const;     /* the value now, as the field starts with it */
	Q_INVOKABLE QVariantList choices(int row) const; /* an enum's values: { text: "blink (2)", value: "2" }; empty: none */
	Q_INVOKABLE QString limitsText(int row) const;   /* "from 0 to 100 %", or empty */
	/* what to ask before writing `text`: past the map's limits, a danger register; empty: write it at once (a text
	 * that is no value is said by write's answer) */
	Q_INVOKABLE QString writeQuestion(int row, const QString &text) const;
	Q_INVOKABLE void write(int row, const QString &text);
	/* a number as a phone's keypad types it, with 0-9 and a decimal point (the Chart's Y range) */
	Q_INVOKABLE static QString plainNumber(const QString &text);
	/* Plot: false when refused (a bytes register; the lines' limit, said by notice) */
	Q_INVOKABLE bool setPlot(int row, bool on);
	/* a register pinned over the list, or unpinned; false when refused (MAX_PINS, said by notice) */
	Q_INVOKABLE bool setPin(int row, bool on);
	Q_INVOKABLE bool pinned(int row) const { return pins_->contains(row); }
	/* a stream's channel on the chart or off; false when refused (the chart's limit of lines, said by notice) */
	Q_INVOKABLE bool setFastPlot(int stream, int channel, bool on);
	/* the legend's Unplot: the line's register (or fast channel) off the chart */
	Q_INVOKABLE void unplotLine(int id);

	/* the window whose frames run sync(): set by phone::loadMain */
	void attachWindow(QQuickWindow *window);
	/* the values from the engine's table into the RegisterModel, at their pace: once a frame, and by a timer when no
	 * frame is drawn */
	void sync();

	/* another language applied: every text of the session's said again in it, the rows' too */
	void retranslate();

	/* tests: the USB bridge connectUsb and the port list use instead of Android's (null: Android's, or none) */
	static void setUsbBridgeForTests(evre::UsbBridge *bridge);
	/* tests: the system's stand-in (the service, the screen, the orientation) instead of Android's (null: Android's) */
	static void setSystemBridgeForTests(SystemBridge *bridge);
	/* tests: off, a map's groups all start open (the rows of the protocol's own are what many of them look at) */
	static void setFirstFoldsForTests(bool on);
	/* tests: the recording ended by the engine as on a full disk (IoEngine::updateStats) */
	void failRecordForTests(const QString &why);

	/* the screen kept on while connected (A-5): saved, on by default */
	bool keepScreenOn() const { return keepScreenOn_; }
	void setKeepScreenOn(bool on);
	/* the Chart's gesture line upright (pinch, drag, double tap) until the finger has used one on the plot: then the
	 * row goes to the plot for good (saved; Help keeps the gestures) */
	bool chartHintSeen() const { return chartHintSeen_; }
	void setChartHintSeen(bool seen);
	/* the Registers screen's line about pinning ("Hold a register to pin it"), shown until the app closes, once (saved) */
	bool pinHintSeen() const { return pinHintSeen_; }
	void setPinHintSeen(bool seen);
	/* the Chart a lane per unit (on by default), or one plot: saved */
	/* the screen shown (Main.qml's tab, 0 the Registers): saved, the next start opens on it */
	int tab() const { return tab_; }
	void setTab(int tab);
	bool chartLanes() const { return chartLanes_; }
	void setChartLanes(bool on);
	/* the Chart turned across by its button, whichever way the phone is held (Main.qml asks Android for landscape while
	 * it shows; off by default: as the phone is held). Saved: many phones have auto-rotate off */
	bool chartTurned() const { return chartTurned_; }
	void setChartTurned(bool on);
	/* the Monitor turned across by its own button, the same way */
	bool monitorTurned() const { return monitorTurned_; }
	void setMonitorTurned(bool on);
	/* the service's notification text while a link is wanted; empty: the service is not up */
	QString serviceText() const { return serviceText_; }
	bool screenKeptOn() const { return screenKeptOn_; }
	/* the app's own motion (the tabs' change, the sheets' slide): off when Android's animations are removed */
	bool motion() const { return motion_; }
	/* the Registers screen's groups folded (their rows hidden under their header), kept per map in
	 * phone/foldedGroups/<the map's device name> and read again with the map */
	QStringList foldedGroups() const { return foldedGroups_; }
	Q_INVOKABLE void setGroupFolded(const QString &group, bool folded);
	/* how many registers the map has in a group (a folded header says it) */
	Q_INVOKABLE int groupSize(const QString &group) const;
	/* Android's back with nothing open (Main.qml's back()): while a link is wanted or a recording runs, the app to the
	 * background as Home does (true: the back is taken); else false, and Android closes the app */
	Q_INVOKABLE bool backToBackground();
	/* "portrait", "landscape" or "" (either), as Main.qml asks for its screen (A-16) */
	QString orientation() const { return orientation_; }
	void setOrientation(const QString &orientation);
	QColor statusBarColor() const { return statusBarColor_; }
	void setStatusBarColor(const QColor &color);
	/* where recordings go: the app's own folder (A-8), "recordings" in Android's external files folder for the app
	 * (Android/data/<package>/files, reached by a file manager and by a PC over USB), else in the app's data folder */
	static QString recordingsFolder();
	/* the app's own folder: the maps handed over by other apps (MapInbox; getFilesDir on Android, where EvreOpen.java
	 * puts them) */
	static QString ownFolder();
	/* a folder of its own for the recordings in place of the app's (phone::useOwnFolder: a test run's, so two runs at
	 * once never write into each other's); empty: the app's */
	static void setDataFolder(const QString &folder);

signals:
	void linkChanged();
	void deviceChanged();
	void mapsChanged(); /* the list of maps */
	void tokensChanged(); /* one kept, or dropped */
	void autoSendChanged();
	void autoSendTextChanged();
	/* a recording ended whole: its file, and "02:31" how long it ran */
	void recordingSaved(const QString &path, const QString &name, const QString &length);
	void mapChanged();
	void settingsChanged();
	void recentsChanged();
	void systemChanged();
	void statsChanged();
	void healthChanged();
	void recordingChanged();
	void recordTimeChanged();
	/* each line of the Log as it is added (LogModel::Level) */
	void message(int level, const QString &text);
	/* a write's answer: ok, or why not (refused by the device, not a value, writes off) */
	void writeAnswered(int row, bool ok, const QString &text);
	/* after a write the device took, the register's first value read since: what it holds (the value column's text) */
	void readBack(int row, const QString &text);
	/* a short word for the screen (the plot's limit, Copy) */
	void notice(const QString &text);
	void chartChanged();
	void monitorChanged();
	void fastChanged();
	void foldsChanged();

private:
	QStringList firstFolds() const;
	/* a text by how it is said: asked again in another language */
	using Words = std::function<QString()>;
	static QString say(const Words &words) { return words ? words() : QString(); }
	void setRecordText(const Words &words);
	void startEngine();
	void findMaps();
	void pushMap();
	void pushPolling();
	void pushLinkOptions();
	void openUsb(const QString &device, int baud);
	void openTcp(const QString &host, int port, const QString &token);
	QString keptToken(const QString &host, int port) const;
	void askedByHand();
	void lookForAwaited();
	void stopAwaiting();
	bool heldOn() const { return (wantConnected_ && !startTry_) || state_ == Connected; }
	QString triesText() const;
	void connectLink();
	void retryConnect();
	void onOpened(const QString &link);
	void lookForAnswer();
	void answered();
	void tellStale();
	void onClosed(const QString &why, const QString &detail);
	void onDeviceInfo(int device, bool ok, quint16 id, quint16 status, const QString &err);
	void onRecordStarted(bool ok, const QString &err);
	void onRecordStopped(const QString &file, quint64 rows);
	void updateRecordTime();
	void findUsbAgain();
	void readPins();
	void readRecents();
	void saveRecents();
	void noteRecent();
	void noteTokenWanted();
	int recentOfLink() const;
	static QString typedNumber(const RegDef &def, const QString &text);
	void updateSystem();
	void readMotion();
	void buzz(); /* the system's short haptic, if any */
	void refreshStats();
	void updateHealth(const evre::Master::Stats &link);
	void clearHealth();
	void markDeviceLost();
	void retryDeviceId();
	void linkDown();
	void onReadDone(quint64 id, bool ok, const QByteArray &data, const QString &err);
	void onWriteDone(quint64 id, bool ok, const QString &err);
	void updatePlotLimit();
	void pushPlotted();
	void showLines();
	void readPlotted();
	void savePlotted() const;
	void saveChartWindow();
	bool streamPlotted(int stream) const;
	void setStream(int stream, bool on);
	void onPlotChanged(int row, bool on);
	void resetStreams();
	void syncChart();
	void pushMonitor();
	void updateStaleAfter();
	double lineGapSeconds() const;
	double sampleRateHz() const;
	static constexpr uint8_t LOGIN_REQUIRED_CODE = 13;
	void logLoginRequired(const QString &error);
	uint8_t slaveOf(const RegDef &def) const;
	QString mapWarning(quint16 id) const;
	void setState(State state, const Words &text, const Words &detail = Words());
	void setDevice(int id, const Words &text, const Words &warning = Words());
	void addLog(LogModel::Level level, const QString &text);
	static evre::UsbBridge *usbBridge();

	QThread *thread_ = nullptr;
	IoEngine *engine_ = nullptr;
	RegisterModel *model_ = nullptr;
	PortList *ports_ = nullptr;
	LogModel *log_ = nullptr;
	RegisterList *list_ = nullptr;
	RegisterList *plotList_ = nullptr;
	PinList *pins_ = nullptr;
	DeviceMap map_;
	QString mapFile_, mapError_;
	Words mapErrorWords_;
	QStringList mapNames_, mapFiles_;
	MapInbox *inbox_ = nullptr;
	RecordingList *recordings_ = nullptr;
	RecordingView *viewer_ = nullptr;
	MathBook *math_ = nullptr;
	void showMath();
	QHash<int, QString> mathShown_; /* the formula of each math line on the chart, by its id */
	void appendMath(const MathLines::Samples &samples);
	quint64 mapGeneration_ = 0;

	State state_ = Off;
	QString linkText_, linkDetail_;
	Words linkWords_, detailWords_;
	bool wantConnected_ = false; /* Connect pressed and not Disconnect: tries go on while Reconnect by itself is on */
	bool connected_ = false;     /* the link is open and has answered */
	bool opened_ = false;        /* it is open */
	QString openedAs_;           /* as the engine describes it */
	quint64 rxAtOpen_ = 0;
	QTimer answerTimer_;
	QElapsedTimer sinceOpen_;
	bool silenceSaid_ = false, silent_ = false;
	quint64 rxSeen_ = 0;         /* the frames received, and when (healthClock_'s ms) they last grew */
	qint64 rxAt_ = 0;
	bool retrying_ = false;      /* a try by itself: not said again in the Log */
	QString valuesOf_;           /* the device whose values the rows hold (its address or USB IDs); empty: none */
	QTimer tellTimer_;           /* a link up: the rows may say "not refreshed" from its end on */
	bool wasUp_ = false;         /* the link wanted has been up: it is reconnected to; else not reached yet */
	QString lastFailure_;        /* why the last try failed: the same reason again is not said again in the Log */
	bool startTry_ = false;      /* the start's own try, not up yet */
	bool started_ = false;       /* startLink came */
	Words loginStop_;            /* a refused token or a device that wants one: why the next close stops the tries */
	bool loginRequiredLogged_ = false; /* "login required" said in the Log, once a connection */
	QTimer reconnectTimer_;
	QTimer statsTimer_;
	quint16 usbVid_ = 0, usbPid_ = 0; /* the USB device's IDs at Connect: found again by them */
	QStringList usbOthers_;      /* the other devices with these IDs then: never taken for it */
	QTimer serviceTimer_;        /* the notification's recording time, once a second */
	QElapsedTimer recordClock_;
	bool keepScreenOn_ = true;
	bool chartHintSeen_ = false, pinHintSeen_ = false;
	bool chartLanes_ = true, chartTurned_ = false, monitorTurned_ = false;
	QStringList foldedGroups_;
	bool screenKeptOn_ = false;
	bool motion_ = true;
	QString serviceText_;
	QString orientation_;
	QColor statusBarColor_;

	/* the last try's link: a try by itself makes the same one */
	bool tcp_ = true;
	QString host_;
	int port_ = 1210;
	QString token_;
	bool remember_ = false; /* token_ kept once the device has taken it */
	QString usbDevice_;
	int baud_ = 115200;
	bool autoReconnect_ = true, connectAtStart_ = true;
	bool polling_ = true;
	int intervalMs_ = 100;
	double pollHz_ = 0;
	bool autoSendAsked_ = false;
	int autoSendCap_ = -1, autoSendChosen_ = 100; /* the device can: 1, cannot: 0, STATUS not read: -1 */
	double autoSendTaken_ = 0, autoSendComes_ = 0; /* the rate written, the frames a second that come */
	QElapsedTimer autoSendSince_;
	void pushAutoSend();
	void onAutoSendSet(bool on, int hz, const QString &err);

	/* the link's health: its counters at the last look, and each rise with when it came (healthClock_'s ms) */
	struct Trouble {
		qint64 at = 0;
		quint64 timeouts = 0, errors = 0, badFrames = 0;
	};
	QVector<Trouble> troubles_;
	Trouble lastCounts_;
	bool countsSeen_ = false;
	QElapsedTimer healthClock_;
	QString healthText_, troubleText_;

	/* a device that answered, over TCP (host, port) or USB (its IDs, and the baud rate it had) */
	struct Recent {
		bool usb = false, token = false;
		QString name, map, host;
		int port = 0, vid = 0, pid = 0, baud = 0;
	};
	QVector<Recent> recents_;
	Recent awaited_;             /* the USB device the start waits for (no name: none) */
	QTimer awaitTimer_;

	int deviceId_ = -1;          /* -1: not read on this link */
	int revision_ = 0;
	QString deviceText_, deviceWarning_;
	Words deviceWords_, warningWords_;
	int idTries_ = 0;            /* DEVICE_ID tried again on this link */
	quint64 idRead_ = 0;         /* the request of that try, 0: none under way */
	QTimer idTimer_;

	/* sync(): the values copied at their pace; each row's engine version copied last */
	QQuickWindow *window_ = nullptr;
	ValuePacer valuePacer_;
	QElapsedTimer valueClock_, sinceSync_;
	QVector<quint64> copiedVersions_;
	QTimer syncTimer_;

	/* writes under way: the request, its row and what it wrote */
	struct PendingWrite {
		int row = -1;
		QString name, what;
	};
	QHash<quint64, PendingWrite> writes_;
	/* a row written: its value read at this table time or later is the read back (one polled before the write and
	 * copied after its answer is not) */
	QHash<int, qint64> readBackFrom_;
	quint64 nextRequest_ = 1;

	bool recording_ = false;
	QString recordFile_, recordText_, recordTime_;
	QString recordFailure_;      /* why the file took no more (a full disk), until its recordStopped */
	Words recordWords_;
	QTimer recordTimer_;

	/* the chart: its lines take the theme's series colours in turn (ChartTab's nextColor_) */
	QPointer<ChartItem> chart_;
	int nextColour_ = 0;
	struct ChartLine {
		int id = 0, colour = 0; /* the register's key or fastLineId; the theme's series colour */
	};
	QVector<ChartLine> chartLines_; /* in the order they were plotted, also while there is no chart to show them */
	bool restoring_ = false;        /* another map's lines go and come: nothing saved, no word about the limit */
	qint64 copiedAtMs_ = 0;         /* the values' last copy, on valueClock_ */
	QTimer windowTimer_;            /* a pinch's window saved once it rests */
	double chartWindow_ = 0;        /* what it saves: at the end of the session the chart is gone before it */
	QVector<std::shared_ptr<fast::Store>> stores_; /* by stream of the map */
	QVector<bool> streamOn_;        /* switched on from here, by stream */
	int tab_ = 0;

	FrameLog *frames_ = nullptr;
	bool monitorShown_ = false, monitoring_ = false;
};
