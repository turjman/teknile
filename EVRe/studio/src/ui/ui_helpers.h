/* SPDX-License-Identifier: Apache-2.0 */
/* Small helpers the parts of the window share: how time lengths are written,
 * and builders of the widgets the theme styles by object name or property
 * (theme.h): cards, muted labels, segmented buttons. How addresses are written
 * is in model/device_map.h (addrText, parseAddress): the model and the API use it too. */
#pragma once

#include <QColor>
#include <QString>
#include <QVector>
#include <functional>

class QAbstractItemView;
class QComboBox;
class QDialog;
class QFont;
class QIcon;
class QMenu;
class QFontMetrics;
class QLabel;
class QLayout;
class QObject;
class QPlainTextEdit;
class QPushButton;
class QStyledItemDelegate;
class QWidget;

/* --------------------------------------------------------------------- text */

/* a number and its unit as one left-to-right piece in a right-to-left window: between U+2066 and U+2069 (an isolate,
 * invisible), so the Arabic around it does not split it ("s 0.886", "MB 122"); left to right, the text as it is */
QString ltrPiece(const QString &text);
/* a text cut to `width` with "…" at its end: in Arabic too a Latin one's end is on the right ("over-…", not "…over-") */
QString cutText(const QFontMetrics &metrics, const QString &text, int width);

/* why a control does nothing while Listen is on: every one of them says the same */
QString listeningText();

/* a table's or a column's cells drawn as ltrPiece ("-3.000 V", "°C" in Arabic, not "V 3.000-" and "C°"): only
 * the drawn text, the cell's data stays plain, so a cell copied (Ctrl+C) carries no isolate */
QStyledItemDelegate *ltrCells(QObject *parent);

/* a time length as the chart's Window and Memory boxes show it: "50 µs", "500 ms", "30 s", "2 min", "1.5 h" (one piece:
 * ltrPiece) */
QString secondsText(double seconds);

/* a span of time as read off the chart: "123 µs", "3.525 ms", "12.35 s" (4 significant digits below a minute),
 * "1 min 23.4 s", "2 h 05 min"; the sign is dropped (one piece: ltrPiece) */
QString durationText(double seconds);

/* a time length as typed: "45" (seconds), "2.5 s", "500 ms", "50 us" (or µs), "3 min", "1 h"; <= 0 if it is not one
 * (ltrPiece's isolates passed over) */
double parseSeconds(const QString &text);

/* text from the map on a button, a check box or a menu: "&" would mark a
 * keyboard shortcut there ("Inputs & outputs" showed as "Inputs _outputs") */
QString noMnemonic(QString text);

/* rich text in a colour: <span style='color:..'>html</span> */
QString coloredSpan(const QString &html, const QColor &color);

/* the maps beside the program: where Open and Save start, and where a first start looks */
QString mapsFolder();

/* The proof of the Android app (A.0) only, until narrow mode (A.2) replaces it: the Chart tab alone, the sidebar folded to
 * its thin bar and no status bar, its rows of controls scrolled sideways, so a phone in landscape (915 x 412) can show it.
 * EVRE_CHART_ONLY=1, or on Android the start intent's extra chartOnly (main.cpp) */
bool chartOnly();

/* ------------------------------------------------------------------ widgets */

/* a card of the sidebar: its title in capitals over the content */
QWidget *card(const QString &title, QLayout *content);

/* secondary text: hints, units, the names in front of boxes */
QLabel *mutedLabel(const QString &text);

/* one checkable part of a segmented choice; position: "first" or "last" (the rounded ends) */
QPushButton *segmentButton(const QString &text, const char *position);

/* a button that opens a menu: the menu, and the theme's chevron for it (theme: QPushButton[menuButton]),
 * the same arrow as the combo boxes' (not Fusion's triangle). Every menu button is made this way. */
void setButtonMenu(QPushButton *button, QMenu *menu);

/* a warning with Cancel (the default) and one button that goes ahead: true when that one was clicked */
bool confirmed(QWidget *parent, const QString &title, const QString &html, const QString &goAhead);

/* a modal dialog over the window without the compositor's (DWM's) open and close animations on Windows: closed with
 * its title bar's X, a dialog fades out while the window's live chart waits behind it (STUDIO.md 27). It also marks
 * the dialog (the property "noAnimation", for the tests); nothing else on Linux. Called where the dialog is made. */
void noWindowAnimation(QWidget *dialog);

/* the system asks for less motion: Windows' Animation effects off (Settings, Accessibility, Visual effects; the switch
 * browsers read as prefers-reduced-motion); Linux has no such switch, the answer is no. What moves by itself (the
 * sidebar's slide) is then shown at its end at once. forceReducedMotion: the tests' answer in place of the system's
 * (1 yes, 0 no, -1 the system's again) */
bool reducedMotion();
void forceReducedMotion(int reduced);

/* The rule for every view with a selection (STUDIO.md 4.11): a click on empty room in it (no row or item under the
 * mouse) clears what it has selected and its current row, and so does Escape while it has the keyboard's focus; what
 * follows the view's selection or current row then shows nothing selected. In a dialog escape is false: Escape
 * closes the dialog there, as in every Qt dialog, and the click still clears. Qt itself does neither: a click on
 * empty room clears the highlight of a table of several rows but keeps its current row, and Escape does nothing. */
void clearSelectionOnEmpty(QAbstractItemView *view, bool escape = true);
/* the same for a read-only text view (the Monitor's frames, the Log): Escape clears the text selected (a click
 * anywhere clears it already, Qt's own) */
void clearSelectionOnEscape(QPlainTextEdit *view);
/* a list or table keeps its current row in view when it gets shorter: a panel opening beside it (the Registers
 * tab's quick-write panel for a read-write register) no longer hides the row just selected. Only a row that was
 * in view is kept, scrolled up or down as little as needed; one scrolled away stays away, and nothing moves sideways */
void keepCurrentInView(QAbstractItemView *view);

/* calls `act` after each new size of the widget (a text to be fitted to its room again) */
void onResized(QWidget *widget, const std::function<void()> &act);

/* a window whose texts wrap: never lower than its layout needs at the width it has. A layout's own minimum counts a text
 * that wraps as it is at the widest: at the narrowest the texts lay over what is above them */
void keepRoomForWraps(QWidget *window);

/* the list of a combo box as wide as its longest entry whenever it opens, also wider than the box (its texts were cut) */
void widePopup(QComboBox *box);

/* the wheel over a combo or a spin box in a form that scrolls: it scrolls the form and never changes the value (a register
 * of the map changed silently under a wheel meant for the form). For the boxes there when it is called */
void wheelScrolls(QWidget *form);

/* the style sheet again, after a change of the object name or of a property it selects on */
void repolish(QWidget *widget);

/* a switch that lets something risky happen (writes): in bold and in colour while it is on; always as wide as in
 * bold, so the row it is in does not move when it turns on. Call it once (off) when the switch is made: the first
 * call reserves the bold width, and made at the first tick the row would move that once. */
void setHighlighted(QWidget *widget, bool on, const QColor &color);

/* the monospace font of the frame monitor and the event log */
QFont monospaceFont();

/* EVReStudio --help, --version or a wrong option: the text on the console it was started from (on Windows the
 * parent's, attached: a program with a window has none of its own; or where its output is sent), else in
 * commandLineWindow. Qt's message box there had a proportional font (the columns did not line up, words wrapped onto
 * lines of their own) and the program's whole path on its first line: the path is cut to the program's name here. */
void showCommandLineText(const QString &text, bool error);
/* the window for it: the text in a fixed-pitch font, not wrapped, as wide as its longest line (within the screen) */
QDialog *commandLineWindow(const QString &text);

/* a pause (two bars) or play (a triangle) icon, both the same size and weight: the font's
 * glyphs for them are not (a big pause beside a small play) */
enum class MediaIcon { Pause, Play };
QIcon mediaIcon(MediaIcon kind, const QColor &color, int size = 14);

/* a warning sign: a triangle with an exclamation mark cut out of it (a tab's icon: the page is not for this) */
QIcon warningIcon(const QColor &color, int size = 14);

/* "look again": a circular arrow, drawn (a font's arrow glyph comes out small and differs from font to font) */
QIcon refreshIcon(const QColor &color, int size = 18);

/* ------------------------------------------------------------ device pickers */

/* a state's dot: a filled circle in its colour, sharp on any screen (beside a device's name) */
QIcon stateDot(const QColor &color, qreal ratio);

/* The Studio's icon, the teknile mark (packaging/icons), in every size the resources hold (16 to 256 px): every
 * window's, set for the whole application by the main window */
QIcon studioIcon();

/* A row of a device picker: a device of a bus (its name, its slave, its state as the dot's colour and in words), or
 * a choice of another kind ("All devices": no dot, the name alone). The row's data is the slave. */
struct PickerDevice {
	QString name;
	int slave = 0;
	QColor dot;    /* invalid: not a device */
	QString state; /* the row's tooltip */
};

/* The rows in a device picker, one look everywhere (the Registers tab, the Map editor, the Monitor, as in the Devices
 * card): the state's dot, then "D1 · slave 1". Rows already there are changed in place, so a list that is open when
 * a device goes offline stays open. current: the data of the row shown. The box has one width whatever the names
 * (devices added or renamed move nothing beside it): a long name is cut ("..."), the row's tooltip has it whole. */
void fillDevicePicker(QComboBox *box, const QVector<PickerDevice> &devices, int current);
