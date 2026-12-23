/* SPDX-License-Identifier: Apache-2.0 */
/* The Registers tab: the map's registers in a table, with their live values.
 *
 *  - over the table: the search (name, address, unit, description), the
 *    groups shown (a menu of check boxes: one, several, or all), Plot shown /
 *    Unplot shown (every numeric register the table shows, on or off the
 *    chart), Allow writes, and + Register.
 *  - the table (RegisterModel through RegisterFilter). ValueDelegate draws
 *    and edits the Value column. A right-click offers plotting, reading now,
 *    one value to the rows selected (a bulk write: bulkTargets), copying,
 *    editing the definition and logging; plotting, reading, copying and
 *    removing act on every row selected and say how many (a row outside the
 *    selection is selected alone first). The header's menu shows or
 *    hides the Decoded column (saved in "ui/decodedColumn"). The columns fit
 *    their content, Decoded as wide as its longest text.
 *  - under it: the selected register in full (the detail line), and the
 *    quick-write panel for it (quick_write_panel.h), or for all of them when
 *    several are selected.
 *
 * The map's definitions are made on the Map editor tab: + Register and "Edit
 * definition" here ask the window to go there (and remove goes through the
 * MapDocument, with undo). Writes, reads and the chart go through the window:
 * see the signals. */
#pragma once

#include <QWidget>
#include <functional>

#include "ui/ui_helpers.h"

class MapDocument;
class QCheckBox;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QMenu;
class QPoint;
class QPushButton;
class QTableView;
class QuickWritePanel;
class RegisterFilter;
class RegisterModel;
struct RegDef;

class RegistersTab : public QWidget {
	Q_OBJECT
public:
	RegistersTab(RegisterModel *model, MapDocument *doc, QWidget *parent = nullptr);

	/* the link state, for the quick-write panel and the bulk write */
	void setConnected(bool connected);
	/* Listen is on: Allow writes unticked and disabled, saying why; nothing here can reach the device */
	void setListening(bool on);
	/* a bus: the device whose registers the table shows (RegDef::slave); -1: every row (one device, or All devices) */
	void setDevice(int slave);
	/* a bus: the devices the picker over the table offers (fillDevicePicker), after "All devices" (shown: -1 for
	 * all); none: one device, no picker */
	void setDevices(const QVector<PickerDevice> &devices, int shown);
	/* a bus: the quick-write panel's broadcast (QuickWritePanel::setBroadcastRule) */
	void setBroadcastRule(std::function<QString(const RegDef &)> rule);
	/* this tab is the one shown, or no longer: the columns and the glow of new values only follow while it is;
	 * shown, the columns make room at once for values that grew meanwhile */
	void setShown(bool shown);
	/* with the window's statistics, twice a second: room for values that grew, and a changed value stops glowing */
	void refreshStatus();
	/* the register in this row of the model made the current one (the detail line and the quick-write panel follow);
	 * false when the search or the groups hide it */
	bool selectRow(int row);
	/* no register selected and none current, as after a click below the rows (the Dump's empty room clears both) */
	void clearSelection();
	/* the Value editor opened on the row (as a double-click on it): false when it is hidden or cannot be written */
	bool editValue(int row);

signals:
	/* a write asked for here: an edit in the table (RegisterModel::writeRequested) or the quick-write panel.
	 * Handled at once (a direct connection): afterwards, written or not, the panel shows the device's value. */
	void writeRequested(int row, const QString &text, const QByteArray &base);
	/* one value to several registers (STUDIO.md 6.6): the rows (two or more, of one type), the text typed (empty:
	 * the dialog asks for it), each row's raw value the write starts from (empty: not read), and the read-only rows
	 * of the selection, left out. An edit of one of them in the table (F2, Enter) comes this way too. */
	void bulkWriteRequested(const QVector<int> &rows, const QString &text, const QVector<QByteArray> &bases,
			const QStringList &leftOut);
	/* "To all devices" in the quick-write panel: a broadcast of the value typed */
	void broadcastRequested(int row, const QString &text);
	/* Read now: the register in this row of the model read at once, from its own device, into the table */
	void readRequested(int row);
	/* Remove all from the chart (the window unticks every Plot) */
	void unplotAllRequested();
	/* one bit field of the register in `row` on the chart (a math line) */
	void plotFieldRequested(int row, int field);
	/* the definition of the register with this uid of this device (RegDef::slave), to edit on the Map editor tab */
	void editDefinitionRequested(quint32 uid, int slave);
	/* the device picker: one device's registers, or every device's (-1) */
	void deviceChosen(int slave);
	/* a new register after the one with this uid (0: after the last), on the Map editor tab */
	void addRegisterRequested(quint32 afterUid);
	/* Allow writes ticked or not (the Devices card's broadcasts follow it) */
	void writesAllowedChanged(bool on);
	/* a short note for the status bar, shown for ms */
	void statusMessage(const QString &text, int ms);
	/* the current register changed (a row of the model; -1: none): the Dump tab selects it too */
	void currentRegisterChanged(int row);
	/* Show in dump: the Dump tab on this row's register */
	void showInDumpRequested(int row);

protected:
	void changeEvent(QEvent *event) override; /* the theme switched: its colours again (Theme::switched) */
	bool eventFilter(QObject *watched, QEvent *event) override; /* F2 on any cell of a row: its value edited */

private:
	/* building the tab */
	QHBoxLayout *buildToolbar();
	QTableView *buildTable();
	QLabel *buildDetail();
	void connectModel();

	/* the menus of the table and of its header */
	void showTableMenu(const QPoint &pos);
	void showHeaderMenu(const QPoint &pos);
	void addDecodedColumnAction(QMenu &menu);
	void showDecodedColumn(bool shown);

	/* the groups shown */
	void refreshGroups();     /* a check box per group of the map, again after every change of the map */
	void fitGroupButton();    /* its width: the search keeps enough to type in */
	void updateGroupButton(); /* the filter and the button follow the groups ticked */
	QStringList groupNames() const; /* the map's groups, in the order they first come */

	/* the chart */
	void plotShown(bool on);  /* every numeric register the table shows now */
	void plotRows(const QVector<int> &rows, bool on); /* these rows of the model: as many as there is room for */
	void updatePlotButton();  /* "Plot shown" or, when they all are, "Unplot shown" */

	/* a bulk write: the rows selected and shown that can be written, with one value for all; the read-only ones left
	 * out; the types when they differ ("u8, f32": no one value for all), empty when they are one */
	struct BulkTargets {
		QVector<int> rows;
		QStringList readOnly;
		QString problem;
	};
	BulkTargets bulkTargets() const;
	void addBulkWriteAction(QMenu &menu); /* "Write to N selected registers…", or why not, as its tooltip */
	void requestBulkWrite(const BulkTargets &targets, const QString &text, int editedRow, const QByteArray &editedBase);
	void updatePanel(bool currentChanged); /* the quick-write panel on the current register, or on all the targets */
	QVector<int> selectedRows() const;     /* the rows selected (rows of the model), in the table's order */
	void addRowActions(QMenu &menu, int row); /* the menu's entries for the row under the mouse, or every row selected */

	/* the map */
	void addRegister();       /* after the selected register, on the Map editor tab */
	void removeRegisters();   /* the rows selected, as one undo step */
	void askRemoveRegisters(); /* several selected: named first, then removed */

	/* the columns */
	void fitColumns(bool shrink); /* every column to its content; shrink: narrower too, not only wider */
	void fitDecoded(bool shrink); /* Decoded: as wide as its longest text; not shrink: wider only */

	void updateDetail();          /* the selected register, in full, under the table */

	RegisterModel *model_;
	MapDocument *doc_;
	RegisterFilter *filter_;      /* the search and the groups */
	bool shown_ = false;
	bool connected_ = false;

	/* the toolbar */
	QLineEdit *search_;
	QPushButton *groupButton_;
	QHBoxLayout *bar_ = nullptr; /* the row over the table */
	QComboBox *device_;          /* a bus: the device shown, or All devices */
	QMenu *groupMenu_;
	QStringList groupsShown_;     /* empty: all */
	QPushButton *plotShownButton_;
	QCheckBox *allowWrites_;
	QCheckBox *glow_;
	QString allowWritesHelp_;    /* its tooltip when not listening */
	bool drawnDark_ = true; /* the look Allow writes' highlight is drawn in */

	QTableView *table_;
	int decodedWidth_ = 0;        /* what the longest decoded text needs */

	/* under the table */
	QLabel *detail_;
	int detailRow_ = -1;          /* the selected register (a row of the model), -1 for none */
	QuickWritePanel *quickWrite_;
};
